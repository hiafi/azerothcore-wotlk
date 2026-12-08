/*
 * mod-dungeon-bosses, Dire Maul D9H: Chain Him Yourselves, Immol'thar's heroic hard mode (spec W 978-1029, Build spec
 * W 1064-1129 HM column IM9 and IM10; hub rulings 56, 58, 59, 127; handoff section 3.5 D9H, 3.7, section 7 #15 A).
 * The package D9 builds at an armed pull (ImmoltharFight.h: RegisterImmoltharHardMode from this AddSC_;
 * boss_immolthar_rework.cpp is never edited). The pure rules and numbers are ImmoltharHardModeLogic.h
 * (DireMaulChains); the job at a named object is KT-DM's kit (DungeonKitObjectJobs.h, DireMaulRework::ForgeJob).
 *
 * D9 runs the hard mode pull itself (the five Binding Pylons dark, no chain, every part at a count of 1, growth every
 * 17 s, the Summoner's pull yell) and every forged chain's life (ForgeChain: the part off, he is held, 20 s, the 3 s
 * strain, the 70% Chain Snap, the part back at 1, the pylon dark again). The package adds:
 *
 *   IM9 Forge the Chain  a Forge job on every dark pylon while chains are left (the kit's ObjectJobs: a human clicks
 *                        the pylon and casts the kit's 5 s Forge the Chain; the bots hold a 5 s Soak at a pylon the
 *                        script names). The first to finish forges that pylon's chain (fight.ForgeChain). While a
 *                        player forges: 12% a second (217900, from him) and the heated chain from the pylon to them
 *                        (217901, a look from the pylon's stalker 301682).
 *   the supply           the 18 Highborne Summoners: each forged chain that snaps kills two (fight.KillSummoners, the
 *                        ones behind that pylon first) and his emote counts them down. A chain on him has reserved
 *                        its two, so the group has nine forges for the fight (ChainsLeft).
 *   IM10 No One Left     the supply spent: the last Summoner's yell, the pylons Shattered, the counts rise every 10 s.
 *   the bots             one pylon at a time is named for the bots once its part's count reaches 3 (the highest count
 *                        first): the nearest DPS bot no Eye is watching holds the Soak there, and stands down while a
 *                        human forges it (the kit).
 *
 * Callbacks (rule 11): the kit's onDone only queues (pylon, taker); OnUpdate forges after the jobs' Update returned.
 * Units come from fight.Summon (D9 despawns them); the jobs are cleared in OnEnd (RB-1).
 *
 * `.dbtest diremaul chains state|forge <pylon>|name <pylon>|spend` (the GM forges a pylon, names one for the bots, or
 * spends the supply now). A command only queues a request; the map thread acts on it in OnUpdate.
 *
 * Mirrored code (AGENTS.md credit rule): none. The package shape follows this module's alzzin_hard_mode.cpp (D4H) and
 * Uldaman's archaedas_hard_mode.cpp (our code).
 */

#include "BossMechanics.h"
#include "Chat.h"
#include "ChatCommand.h"
#include "Creature.h"
#include "DireMaulKit.h"
#include "DireMaulRework.h"
#include "DireMaulTestCommand.h"
#include "DungeonKit.h"
#include "DungeonKitObjectJobs.h"
#include "GameObject.h"
#include "ImmoltharFight.h"
#include "ImmoltharHardModeLogic.h"
#include "InstanceScript.h"
#include "Map.h"
#include "MechanicDescriptor.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "Spell.h"
#include "SpellInfo.h"
#include "StringFormat.h"
#include "WorldSession.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <utility>
#include <vector>

using namespace Acore::ChatCommands;
using namespace DireMaulChains;
using DireMaulImmolthar::ImmoltharFight;
using DireMaulImmolthar::ImmoltharHardMode;
using DireMaulImmolthar::PylonStatus;

namespace
{
    bool CastingForge(Player const* p)
    {
        Spell const* spell = p->GetCurrentSpell(CURRENT_GENERIC_SPELL);
        return spell && spell->GetSpellInfo() && spell->GetSpellInfo()->Id == DireMaulRework::SPELL_KIT_FORGE;
    }

    // A finished Forge job (the kit's onDone queues it; OnUpdate forges).
    struct Forged
    {
        uint32 pylon = 0;
        ObjectGuid taker;
    };
    using ForgedQueue = std::vector<Forged>;

    // A `.dbtest` request, applied on the map thread.
    enum class Request : uint8
    {
        Forge, Name, Spend
    };

    struct TestRequest
    {
        Request what = Request::Forge;
        uint32 pylon = 0;
        ObjectGuid player;
    };

    class ChainHimYourselves;

    // `.dbtest diremaul chains` finds the running package by {instance id, Immol'thar's guid} (map threads register,
    // the command reads: one lock; RB-78).
    using RunKey = std::pair<uint32, uint64>;

    std::mutex& RunningLock()
    {
        static std::mutex lock;
        return lock;
    }

    std::map<RunKey, ChainHimYourselves*>& Running()
    {
        static std::map<RunKey, ChainHimYourselves*> running;
        return running;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The package: one per armed pull (D9 owns it and destroys it after OnEnd)
    // ----------------------------------------------------------------------------------------------------------------
    class ChainHimYourselves final : public ImmoltharHardMode
    {
    public:
        explicit ChainHimYourselves(ImmoltharFight& fight)
        {
            if (Creature* boss = fight.Boss())
                _key = { boss->GetInstanceId(), boss->GetGUID().GetRawValue() };
            std::lock_guard<std::mutex> guard(RunningLock());
            Running()[_key] = this;
            _state = "engaging";
        }

        ~ChainHimYourselves() override
        {
            Unregister();
        }

        // ---- the hooks ----------------------------------------------------------------------------------------------

        void OnEngage(ImmoltharFight& fight) override
        {
            Creature* boss = fight.Boss();
            if (!boss)
                return;
            _engaged = true;
            _summonersAtPull = uint32(fight.Summoners().size());
            for (uint32 i = 0; i < kPartCount; ++i)
                Heat(fight, i);
            fight.Log("chains-armed", Acore::StringFormat("summoners={} chains-left={} counts={}", _summonersAtPull,
                ChainsLeftNow(fight), CountsText(fight)));
            if (NoOneLeft(_summonersAtPull, fight.ChainCount()))
            {
                EnterNoOneLeft(fight, "pull");     // fewer than two Summoners stood on the ring
                return;
            }
            Reconcile(fight);
        }

        void OnUpdate(ImmoltharFight& fight, uint32 diff) override
        {
            Creature* boss = fight.Boss();
            if (!_engaged || _ended || !boss)
                return;
            TakeRequests(fight);
            _jobs.Update(boss, diff);
            TakeForged(fight);
            _pollMs += diff;
            if (_pollMs >= Tune::kPollMs)
            {
                _pollMs = 0;
                Reconcile(fight);
                NameForBots(fight);
                UpdateBurn(fight);
            }
            _stateMs += diff;
            if (_stateMs >= Tune::kStateEveryMs)
            {
                _stateMs = 0;
                PublishState(fight);
            }
        }

        void OnChain(ImmoltharFight& fight, uint32 pylon, bool forged) override
        {
            if (!_engaged || _ended || pylon >= kPartCount)
                return;
            StopHeat(fight, pylon);
            if (forged)
            {
                ++_forges;
                fight.Log("chains-forged", Acore::StringFormat("pylon={} part={} chains={} chains-left={}", pylon,
                    DireMaulImmolthar::PartName(PartOfPylon(pylon)), fight.ChainCount(), ChainsLeftNow(fight)));
                Reconcile(fight);   // the last chain left closes every other job
                return;
            }
            Snapped(fight, pylon);
        }

        void OnGrowth(ImmoltharFight& fight) override
        {
            if (_engaged && !_ended)
                NameForBots(fight);
        }

        void OnEnd(ImmoltharFight& fight, bool won) override
        {
            if (_ended)
                return;
            _ended = true;
            Creature* boss = fight.Boss();
            fight.Log("chains-end", Acore::StringFormat("won={} forges={} snaps={} summoners-killed={} no-one-left={} "
                "burns={} named={} refused={}", won ? 1 : 0, _forges, _snaps, _summonersKilled,
                _noOneLeftAt ? Acore::StringFormat("{}s", _noOneLeftAt / 1000) : std::string("no"), _burns, _named,
                _refused));
            if (boss)
                _jobs.Clear(boss);      // interrupts any human forging, drops the bots' Soaks and anchors
            for (uint32 i = 0; i < kPartCount; ++i)
                StopHeat(fight, i);
            if (InstanceScript* instance = fight.Instance())
                for (uint32 spell : { uint32(SPELL_FORGE_HEAT), uint32(DireMaulRework::SPELL_KIT_FORGED) })
                    instance->DoRemoveAurasDueToSpellOnPlayers(spell);
            _job = {};
            _heat = {};
            _heatOn = {};
            _forged->clear();
            _burnNext.clear();
            _engaged = false;
            {
                std::lock_guard<std::mutex> guard(RunningLock());
                _requests.clear();
                _state = "ended";
            }
            Unregister();
        }

        void DescribeExtra(ImmoltharFight& /*fight*/, BossMechanics::Descriptor& d) override
        {
            // The heat stalkers and the bots' dwell anchors are scenery (not selectable anyway).
            d.ignores.emplace_back(NPC_FORGE_HEAT);
            d.ignores.emplace_back(DireMaulRework::NPC_KIT_DWELL_POINT);
        }

        std::string Describe() const override
        {
            std::lock_guard<std::mutex> guard(RunningLock());
            return _state;
        }

        // ---- `.dbtest` (any thread: queue only) ---------------------------------------------------------------------

        void Queue(TestRequest r)
        {
            // Called under RunningLock by the command.
            _requests.push_back(r);
        }

        std::string StateLocked() const
        {
            return _state;
        }

    private:
        // ---- the supply ---------------------------------------------------------------------------------------------

        uint32 ChainsLeftNow(ImmoltharFight& fight) const
        {
            return _noOneLeftAt ? 0u : ChainsLeft(uint32(fight.Summoners().size()), fight.ChainCount());
        }

        // A forged chain snapped (D9 already put the part back at 1 and the pylon dark).
        void Snapped(ImmoltharFight& fight, uint32 pylon)
        {
            ++_snaps;
            SnapSupply const s = OnSnap(uint32(fight.Summoners().size()), fight.ChainCount());
            if (s.spent && !_spentSaid)
                _spentSaid = fight.SummonerSay(DireMaulImmolthar::YELL_SUMMONER_SPENT);   // the last one, then he dies
            uint32 const killed = s.kill ? fight.KillSummoners(s.kill, pylon) : 0;
            _summonersKilled += killed;
            uint32 const left = uint32(fight.Summoners().size());
            fight.BossEmote(SnapEmote(left));
            fight.Log("chains-snapped", Acore::StringFormat("pylon={} killed={} left={} chains={} chains-left={}",
                pylon, killed, left, fight.ChainCount(), ChainsLeft(left, fight.ChainCount())));
            if (NoOneLeft(left, fight.ChainCount()))
                EnterNoOneLeft(fight, "snap");
            else
                Reconcile(fight);   // the pylon is dark again (a new object): its job opens anew
        }

        // IM10: the pylons shatter and the counts rise every 10 s for the rest of the fight.
        void EnterNoOneLeft(ImmoltharFight& fight, char const* why)
        {
            if (_noOneLeftAt)
                return;
            _noOneLeftAt = std::max<uint64>(fight.ClockMs(), 1);
            if (!_spentSaid)
                _spentSaid = fight.SummonerSay(DireMaulImmolthar::YELL_SUMMONER_SPENT);
            // An odd Summoner left over (a ring that was not 18 at the pull) goes with the rest.
            if (uint32 const leftover = uint32(fight.Summoners().size()))
                _summonersKilled += fight.KillSummoners(leftover, 0);
            Creature* boss = fight.Boss();
            for (uint32 i = 0; i < kPartCount; ++i)
            {
                if (_job[i] && boss)
                    _jobs.Close(boss, _job[i]);
                _job[i] = 0;
                StopHeat(fight, i);
                fight.SetPylonState(i, PylonStatus::Shattered);   // a chain still on him ends with it
            }
            fight.SetGrowthPeriod(Tune::kNoOneLeftGrowthMs);
            fight.Log("chains-no-one-left", Acore::StringFormat("why={} spent-yell={} counts={} growth={}s", why,
                _spentSaid ? 1 : 0, CountsText(fight), Tune::kNoOneLeftGrowthMs / 1000));
        }

        // ---- the jobs -----------------------------------------------------------------------------------------------

        // Keeps exactly one Forge job on every dark pylon while chains are left, and none otherwise. A pylon's object
        // changes with its state (a new guid), so a job on an old object is closed and a new one opened.
        void Reconcile(ImmoltharFight& fight)
        {
            Creature* boss = fight.Boss();
            if (!boss || _ended)
                return;
            uint32 const left = ChainsLeftNow(fight);
            for (uint32 i = 0; i < kPartCount; ++i)
            {
                if (_job[i] && !_jobs.IsOpen(_job[i]))
                    _job[i] = 0;    // done (the kit closed it) or its object was lost
                bool const dark = fight.PylonState(i) == uint32(PylonStatus::Dark);
                GameObject* go = fight.Pylon(i);
                if (_job[i])
                {
                    bool const sameObject = go && _jobs.JobOn(go->GetGUID()) == _job[i];
                    if (dark && sameObject && left && !_noOneLeftAt)
                        continue;
                    _jobs.Close(boss, _job[i]);
                    _job[i] = 0;
                    StopHeat(fight, i);
                }
                if (dark && go && left && !_noOneLeftAt)
                    Open(fight, i, go);
            }
        }

        void Open(ImmoltharFight& fight, uint32 i, GameObject* go)
        {
            std::weak_ptr<ForgedQueue> const queue = _forged;
            DungeonKit::ObjectJobSpec spec = DireMaulRework::ForgeJob("immolthar",
                [queue, i](Player* taker, GameObject* /*object*/)
                {
                    if (auto q = queue.lock())
                        q->push_back({ i, taker ? taker->GetGUID() : ObjectGuid::Empty });
                });
            spec.who.excludeAuras.push_back(DireMaulImmolthar::SPELL_GAZE);    // "a DPS bot no Eye is watching"
            spec.tag = kTagForge;
            _job[i] = _jobs.Open(fight.Boss(), go, std::move(spec));
            if (!_job[i])
                fight.Log("chains-job-refused", Acore::StringFormat("pylon={}", i));
        }

        // The bots (spec "Bots"): name one pylon whose part reached kNameAtCount, the highest count first.
        void NameForBots(ImmoltharFight& fight)
        {
            Creature* boss = fight.Boss();
            if (!boss || _noOneLeftAt)
                return;
            PylonViews views{};
            Counts counts{};
            uint32 named = 0;
            for (uint32 i = 0; i < kPartCount; ++i)
            {
                views[i].dark = fight.PylonState(i) == uint32(PylonStatus::Dark);
                views[i].open = _job[i] && _jobs.IsOpen(_job[i]);
                views[i].named = views[i].open && _jobs.IsNamed(_job[i]);
                counts[i] = fight.PartCount(PartOfPylon(i));
                named += views[i].named ? 1 : 0;
            }
            std::optional<uint32> const pick = PylonToName(counts, views, ChainsLeftNow(fight), named);
            if (!pick || !_jobs.NameForBots(boss, _job[*pick]))
                return;
            ++_named;
            fight.Log("chains-named", Acore::StringFormat("pylon={} part={} count={}", *pick,
                DireMaulImmolthar::PartName(PartOfPylon(*pick)), counts[*pick]));
        }

        // Finished jobs, after the kit's Update returned (rule 11).
        void TakeForged(ImmoltharFight& fight)
        {
            if (_forged->empty())
                return;
            ForgedQueue done;
            done.swap(*_forged);
            for (Forged const& f : done)
            {
                Player* taker = f.taker.IsEmpty() ? nullptr : ObjectAccessor::GetPlayer(*fight.Boss(), f.taker);
                Forge(fight, f.pylon, taker, "job");
            }
        }

        // The chain of `pylon` takes hold of him (refused when the supply is spent).
        bool Forge(ImmoltharFight& fight, uint32 pylon, Player* by, char const* how)
        {
            Creature* boss = fight.Boss();
            if (!boss || pylon >= kPartCount)
                return false;
            uint32 const left = ChainsLeftNow(fight);
            if (_job[pylon])
            {
                _jobs.Close(boss, _job[pylon]);
                _job[pylon] = 0;
            }
            StopHeat(fight, pylon);
            bool const ok = left && fight.ForgeChain(pylon, by);
            if (!ok)
            {
                ++_refused;
                fight.Log("chains-forge-refused", Acore::StringFormat("pylon={} by={} how={} chains-left={} state={}",
                    pylon, by ? by->GetName() : "-", how, left,
                    DireMaulImmolthar::PylonStatusName(PylonStatus(fight.PylonState(pylon)))));
                Reconcile(fight);
                return false;
            }
            fight.Log("chains-forge", Acore::StringFormat("pylon={} by={} bot={} how={}", pylon,
                by ? by->GetName() : "-", by && DireMaulRework::IsBotPlayer(by) ? 1 : 0, how));
            return true;
        }

        // ---- IM9 the forge's burn and look --------------------------------------------------------------------------

        // Each poll: who forges now (a human casting Forge the Chain at a pylon with an open job, or the bot holding a
        // named pylon's Soak while no human casts there). Each forger burns 12% at once and every second after (their
        // own clock: five ticks in a 5 s forge, 60%), and the pylon's heated chain runs onto them.
        void UpdateBurn(ImmoltharFight& fight)
        {
            Creature* boss = fight.Boss();
            if (!boss)
                return;
            uint64 const now = fight.ClockMs();
            std::vector<Player*> const players = fight.FightPlayers();
            std::array<Player*, kPartCount> forger{};
            std::array<bool, kPartCount> human{};
            std::vector<Player*> forging;
            for (Player* p : players)
            {
                if (!CastingForge(p))
                    continue;
                std::optional<uint32> const at = NearestOpenPylon(fight, p, Tune::kForgeUseRangeYd);
                if (!at)
                    continue;
                forging.push_back(p);
                human[*at] = true;
                if (!forger[*at])
                    forger[*at] = p;
            }
            for (uint32 i = 0; i < kPartCount; ++i)
            {
                if (human[i] || !_job[i] || !_jobs.IsNamed(_job[i]))
                    continue;
                if (Player* bot = BotOnPylon(fight, players, i))
                {
                    forging.push_back(bot);
                    forger[i] = bot;
                }
            }

            std::map<ObjectGuid, uint64> next;
            for (Player* p : forging)
            {
                auto const it = _burnNext.find(p->GetGUID());
                uint64 due = it != _burnNext.end() ? it->second : now;
                if (now >= due)
                {
                    int32 const amount = int32(std::max<uint32>(1u, fight.RefFlatOn(p, Tune::kForgeBurnPct)));
                    boss->CastCustomSpell(p, SPELL_FORGE_BURN, &amount, nullptr, nullptr, true);
                    ++_burns;
                    due = std::max<uint64>(due + Tune::kForgeBurnTickMs, now + Tune::kForgeBurnTickMs / 2);
                }
                next[p->GetGUID()] = due;
            }
            _burnNext.swap(next);   // a player who stopped forging starts a fresh clock next time

            for (uint32 i = 0; i < kPartCount; ++i)
            {
                if (forger[i])
                    KeepHeat(fight, i, forger[i]);
                else
                    StopHeat(fight, i);
            }
        }

        // The open job's pylon nearest `p` within `range` (2D).
        std::optional<uint32> NearestOpenPylon(ImmoltharFight& fight, Player const* p, float range)
        {
            std::optional<uint32> best;
            float bestDist = range;
            for (uint32 i = 0; i < kPartCount; ++i)
            {
                if (!_job[i])
                    continue;
                GameObject* go = fight.Pylon(i);
                if (!go)
                    continue;
                float const d = p->GetExactDist2d(go);
                if (d <= bestDist)
                {
                    bestDist = d;
                    best = i;
                }
            }
            return best;
        }

        // The bot holding pylon `i`'s Soak: the nearest damage-dealer bot (the job's role, ForgeJob) inside its circle
        // and z band that no Eye watches. A tank or healer standing near the pylon is never burned (R-1-W m2).
        Player* BotOnPylon(ImmoltharFight& fight, std::vector<Player*> const& players, uint32 i)
        {
            GameObject* go = fight.Pylon(i);
            if (!go)
                return nullptr;
            BossMechanics::RoleProvider const& roles = BossMechanics::GetRoleProvider();
            Player* best = nullptr;
            float bestDist = Tune::kForgeBotRadiusYd;
            for (Player* p : players)
            {
                if (!DireMaulRework::IsBotPlayer(p) || p->HasAura(DireMaulImmolthar::SPELL_GAZE))
                    continue;
                if (!BossMechanics::HasRole(roles.Get(fight.Boss(), p), BossMechanics::Role::Damage))
                    continue;
                if (std::fabs(p->GetPositionZ() - go->GetPositionZ()) > Tune::kForgeZBandYd)
                    continue;
                float const d = p->GetExactDist2d(go);
                if (d <= bestDist)
                {
                    bestDist = d;
                    best = p;
                }
            }
            return best;
        }

        // The stalker on pylon `i` (made at the pull through the fight's Summon; made again if lost).
        Creature* Heat(ImmoltharFight& fight, uint32 i)
        {
            Creature* boss = fight.Boss();
            if (!boss || i >= kPartCount)
                return nullptr;
            if (Creature* c = ObjectAccessor::GetCreature(*boss, _heat[i]); c && c->IsAlive())
                return c;
            Position at = fight.PylonSpot(i);
            at.m_positionZ += Tune::kHeatHeightYd;
            Creature* c = fight.Summon(NPC_FORGE_HEAT, at);
            if (c)
                c->SetReactState(REACT_PASSIVE);
            _heat[i] = c ? c->GetGUID() : ObjectGuid::Empty;
            _heatOn[i] = ObjectGuid::Empty;
            return c;
        }

        void KeepHeat(ImmoltharFight& fight, uint32 i, Player* target)
        {
            Creature* c = Heat(fight, i);
            if (!c)
                return;
            if (_heatOn[i] == target->GetGUID() && c->FindCurrentSpellBySpellId(SPELL_FORGE_HEAT))
                return;
            c->InterruptNonMeleeSpells(false);
            c->CastSpell(target, SPELL_FORGE_HEAT, true);
            _heatOn[i] = target->GetGUID();
        }

        void StopHeat(ImmoltharFight& fight, uint32 i)
        {
            if (i >= kPartCount || _heatOn[i].IsEmpty())
                return;
            _heatOn[i] = ObjectGuid::Empty;
            Creature* boss = fight.Boss();
            if (Creature* c = boss ? ObjectAccessor::GetCreature(*boss, _heat[i]) : nullptr)
                c->InterruptNonMeleeSpells(false);
        }

        // ---- `.dbtest` ----------------------------------------------------------------------------------------------

        void TakeRequests(ImmoltharFight& fight)
        {
            std::vector<TestRequest> requests;
            {
                std::lock_guard<std::mutex> guard(RunningLock());
                requests.swap(_requests);
            }
            for (TestRequest const& r : requests)
            {
                switch (r.what)
                {
                    case Request::Forge:
                        Forge(fight, r.pylon, r.player.IsEmpty() || !fight.Boss() ? nullptr
                            : ObjectAccessor::GetPlayer(*fight.Boss(), r.player), "dbtest");
                        break;
                    case Request::Name:
                        if (r.pylon < kPartCount && _job[r.pylon] && fight.Boss()
                            && _jobs.NameForBots(fight.Boss(), _job[r.pylon]))
                        {
                            ++_named;
                            fight.Log("chains-named", Acore::StringFormat("pylon={} (dbtest)", r.pylon));
                        }
                        break;
                    case Request::Spend:
                        EnterNoOneLeft(fight, "dbtest");
                        break;
                }
                fight.Log("chains-dbtest", Acore::StringFormat("request={} pylon={}", uint32(r.what), r.pylon));
            }
        }

        static std::string CountsText(ImmoltharFight& fight)
        {
            std::string s;
            for (uint32 i = 0; i < kPartCount; ++i)
                s += Acore::StringFormat("{}{}", i ? "/" : "", fight.PartCount(PartOfPylon(i)));
            return s;
        }

        void PublishState(ImmoltharFight& fight)
        {
            std::string jobs;
            for (uint32 i = 0; i < kPartCount; ++i)
                jobs += Acore::StringFormat("{}{}", i ? "," : "", !_job[i] ? "-" : _jobs.IsNamed(_job[i]) ? "named"
                    : "open");
            std::string s = Acore::StringFormat("t={}s summoners={} chains={} chains-left={} counts={} jobs={} "
                "forges={} snaps={} burns={} no-one-left={}", fight.ClockMs() / 1000, fight.Summoners().size(),
                fight.ChainCount(), ChainsLeftNow(fight), CountsText(fight), jobs, _forges, _snaps, _burns,
                _noOneLeftAt ? Acore::StringFormat("{}s", _noOneLeftAt / 1000) : std::string("no"));
            std::lock_guard<std::mutex> guard(RunningLock());
            _state = std::move(s);
        }

        void Unregister()
        {
            std::lock_guard<std::mutex> guard(RunningLock());
            auto it = Running().find(_key);
            if (it != Running().end() && it->second == this)
                Running().erase(it);
        }

        RunKey _key{ 0, 0 };
        DungeonKit::ObjectJobs _jobs;
        std::shared_ptr<ForgedQueue> _forged = std::make_shared<ForgedQueue>();
        std::array<uint32, kPartCount> _job{};          // the open Forge job on each pylon (0: none)
        std::array<ObjectGuid, kPartCount> _heat{};     // each pylon's heat stalker
        std::array<ObjectGuid, kPartCount> _heatOn{};   // whom its heated chain runs to now
        std::vector<TestRequest> _requests;             // under RunningLock
        std::string _state;                             // under RunningLock
        std::map<ObjectGuid, uint64> _burnNext;        // each forger's next burn on the fight clock
        uint64 _noOneLeftAt = 0;                        // fight clock at IM10 (0: not yet)
        uint32 _pollMs = 0;
        uint32 _stateMs = 0;
        uint32 _summonersAtPull = 0;
        uint32 _summonersKilled = 0;
        uint32 _forges = 0;
        uint32 _snaps = 0;
        uint32 _burns = 0;
        uint32 _named = 0;
        uint32 _refused = 0;
        bool _spentSaid = false;
        bool _engaged = false;
        bool _ended = false;
    };

    // ----------------------------------------------------------------------------------------------------------------
    // `.dbtest diremaul chains <subcommand>`
    // ----------------------------------------------------------------------------------------------------------------

    char constexpr kNotRunning[] = "Chain Him Yourselves is not running (an armed heroic pull of Immol'thar).";

    // Queues `r` on the running package of the Immol'thar near the GM; false (with an error) when none runs.
    bool Send(ChatHandler* handler, TestRequest r, char const* what)
    {
        if (!DireMaulTest::RequireDireMaul(handler))
            return false;
        Creature* boss = DireMaulTest::FindBoss(handler, DireMaulRework::NPC_IMMOLTHAR);
        if (!boss)
            return false;
        {
            std::lock_guard<std::mutex> guard(RunningLock());
            auto it = Running().find({ boss->GetInstanceId(), boss->GetGUID().GetRawValue() });
            if (it == Running().end())
            {
                handler->SendErrorMessage(kNotRunning);
                return false;
            }
            it->second->Queue(r);
        }
        handler->PSendSysMessage("chains: {} (queued for the next update).", what);
        return true;
    }

    bool HandleState(ChatHandler* handler)
    {
        if (!DireMaulTest::RequireDireMaul(handler))
            return false;
        Creature* boss = DireMaulTest::FindBoss(handler, DireMaulRework::NPC_IMMOLTHAR);
        if (!boss)
            return false;
        handler->PSendSysMessage("chains: registered={} heroic={}",
            DireMaulImmolthar::ImmoltharHardModeRegistered() ? 1 : 0, DungeonKit::IsHeroicMap(boss) ? 1 : 0);
        std::lock_guard<std::mutex> guard(RunningLock());
        auto it = Running().find({ boss->GetInstanceId(), boss->GetGUID().GetRawValue() });
        handler->PSendSysMessage("chains: {}", it == Running().end() ? std::string(kNotRunning)
            : it->second->StateLocked());
        return true;
    }

    bool HandleForge(ChatHandler* handler, uint32 pylon)
    {
        if (pylon >= kPartCount)
        {
            handler->SendErrorMessage("A pylon is 0 to 4 (0 Sight, 1 Maw, 2 Gate, 3 Limbs, 4 Rage).");
            return false;
        }
        Player* gm = handler->GetSession() ? handler->GetSession()->GetPlayer() : nullptr;
        return Send(handler, { Request::Forge, pylon, gm ? gm->GetGUID() : ObjectGuid::Empty },
            "forge that pylon's chain now (IM9, as if a player finished the channel)");
    }

    bool HandleName(ChatHandler* handler, uint32 pylon)
    {
        if (pylon >= kPartCount)
        {
            handler->SendErrorMessage("A pylon is 0 to 4 (0 Sight, 1 Maw, 2 Gate, 3 Limbs, 4 Rage).");
            return false;
        }
        return Send(handler, { Request::Name, pylon, ObjectGuid::Empty },
            "name that pylon for the bots (IM9, the Soak at its job)");
    }

    bool HandleSpend(ChatHandler* handler)
    {
        return Send(handler, { Request::Spend, 0, ObjectGuid::Empty },
            "No One Left now (IM10: the Summoners die, the pylons shatter, growth every 10 s)");
    }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "state", HandleState, SEC_GAMEMASTER, Console::No },
            { "forge", HandleForge, SEC_GAMEMASTER, Console::No },
            { "name",  HandleName,  SEC_GAMEMASTER, Console::No },
            { "spend", HandleSpend, SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_immolthar_hard_mode()
{
    // The package for every armed pull (D9 asks only at a heroic pull with the West flag; checked again here).
    DireMaulImmolthar::RegisterImmoltharHardMode([](ImmoltharFight& fight) -> std::unique_ptr<ImmoltharHardMode>
    {
        if (!fight.Boss() || !fight.Heroic() || !fight.HardMode())
            return nullptr;
        return std::make_unique<ChainHimYourselves>(fight);
    });
    // "immolthar" is D9's key (RegisterBoss refuses a duplicate): the hard mode's table is "chains".
    DireMaulTest::RegisterBoss("chains", TestCommands());
}
