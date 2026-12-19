/*
 * mod-dungeon-bosses, Dire Maul D4H: The Nightmare Grove, Alzzin the Wildshaper's heroic hard mode (spec E 806-889,
 * Build spec E 944-1031 HM column AZ11-AZ19; hub rulings 26, 29-34; handoff section 3.5 D4H, 3.7, section 7 #15 A,
 * #29 A). The package D4 builds at an armed pull (AlzzinFight.h: RegisterAlzzinHardMode from this AddSC_;
 * boss_alzzin_rework.cpp is never edited). The pure rules and numbers are AlzzinHardModeLogic.h (DireMaulGrove);
 * Turned is KT-DM's kit (DungeonKitTurned.h, DireMaulRework::TurnedTemplate, spell 217220).
 *
 *   AZ11 Corruption    a personal meter 0 to 100 (the stacking debuff 217500 shows it; the package's Meters is the
 *                      truth, reasserted every second). Gains: each Felvine Pulse 2 per tendril; standing on a
 *                      tendril 5 a second; the Wither pulse, the wolf's run and Thorn Blades 25; a Shard 15; a Fel
 *                      Seep patch 5 a second; Bonds 3 a second; the Meteor 45 split; a Lash 5; the Heir's drain 1 a
 *                      second. Nothing while Turned or inside Ironbark's ward.
 *   AZ12 Fel Seep      at 33 and over: a 3 yd patch under the player every 5 s (20 s, 30% a second, 1.5 s warning).
 *   AZ13 the Gift      at 66: +50% damage and healing for 20 s; its end jumps the meter to 100 unless a Dream seat
 *                      cleansed it while it ran (the buff is kept either way).
 *   AZ14 Turned        at 100 (anyone, the tank included): the kit's charm, released at half health back at 50.
 *                      Every living player Turned: the kit's KillTurned (a wipe).
 *   AZ15 the Dream     every 30 s (not in phase 3): a 6 yd bloom 6 to 30 yd from him, clear of tendrils, 10 s, 3
 *                      seats; a seat sets the meter to 0 and wards 10 s (Ironbark's line).
 *   AZ16 Thorn Blades  every 25 s from 15 s: two players marked 3 s, the line through them locks (10 yd past each) and
 *                      erupts 1.5 s later: 90% and 25 Corruption on the line, and every tendril it crosses is severed.
 *   AZ17 Bonds         phase 2 on, every 30 s: the tank and one other tethered; after 2 s, each second they stand
 *                      more than 5 yd apart: 10% and 3 Corruption each. Ends when they meet (or 30 s, or a loss).
 *   AZ18 Fel Meteor    phase 2 on, every 40 s: 8 yd on a player's spot, 4 s; 200% and 45 Corruption split among the
 *                      bodies inside; nobody: 100% to everyone, no Corruption.
 *   AZ19 the Heir      at 30%: D4's BeginHeir; then every 3 s each tendril lashes the player nearest its tip (30%,
 *                      5 Corruption), and everyone gains 1 a second.
 *
 * Callbacks (rule 11): registry OnHit callbacks (D4's hazards through OnHazardHit, this package's Fel Seep and Blades)
 * only queue a gain; the queue is applied in OnUpdate. Every unit the package makes comes from fight.Summon (D4
 * despawns them) and every registry handle goes to fight.Track (canceled with the fight).
 *
 * Cleanup (RB-1): OnEnd releases every Turned player (ReleaseAll), takes the package's auras off every player on the
 * map and clears its state. Nothing is saved: the next armed pull builds a new package.
 *
 * `.dbtest diremaul grove state|corruption <n>|turn|dream|blades|bonds|meteor|seep|lash|heir` (the selected player
 * where one is named). A command only queues a request; the map thread acts on it in OnUpdate.
 *
 * Mirrored code (AGENTS.md credit rule): none. The package shape follows this module's Uldaman archaedas_hard_mode.cpp
 * (our code).
 */

#include "AlzzinFight.h"
#include "AlzzinHardModeLogic.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "ChatCommand.h"
#include "Creature.h"
#include "CreatureTextMgr.h"
#include "DireMaulKit.h"
#include "DireMaulRework.h"
#include "DireMaulTestCommand.h"
#include "DungeonKit.h"
#include "DungeonKitTurned.h"
#include "InstanceScript.h"
#include "Map.h"
#include "MechanicDescriptor.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "SpellAuras.h"
#include "StringFormat.h"
#include <algorithm>
#include <cmath>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <random>
#include <string>
#include <utility>
#include <vector>

using namespace Acore::ChatCommands;
using namespace DireMaulGrove;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;
using DireMaulAlzzin::AlzzinFight;
using DireMaulAlzzin::AlzzinHardMode;
using DireMaulAlzzin::Hazard;
using DireMaulAlzzin::TendrilInfo;

namespace
{
    uint8 constexpr kSchoolPhysical = 0;    // SPELL_SCHOOL_NORMAL
    uint8 constexpr kSchoolFire = 2;        // SPELL_SCHOOL_FIRE

    Milliseconds Ms(uint64 ms)
    {
        return Milliseconds(ms);
    }

    float Rand01()
    {
        static thread_local std::mt19937 rng{ std::random_device{}() };
        return std::uniform_real_distribution<float>(0.f, 1.f)(rng) * 0.999999f;
    }

    std::size_t RandBelow(std::size_t n)
    {
        return n ? std::min(n - 1, std::size_t(Rand01() * float(n))) : 0;
    }

    Vec2 Plane(Position const& p)
    {
        return { p.GetPositionX(), p.GetPositionY() };
    }

    // The vmap floor under (x, y) inside his cavern's z band (rule 51), else the cavern's floor (D4's rule).
    float FloorAt(WorldObject const* o, Vec2 p)
    {
        using namespace DireMaulAlzzin;
        if (!o || !o->GetMap())
            return kFloorZ;
        float const z = o->GetMap()->GetHeight(o->GetPhaseMask(), p.x, p.y, kFloorZ + 4.f, true, 8.f);
        return z >= kCavernZMin && z <= kCavernZMax ? z : kFloorZ;
    }

    Position At(WorldObject const* o, Vec2 p)
    {
        return Position(p.x, p.y, FloorAt(o, p), 0.f);
    }

    bool Counts(Player const* p)
    {
        return p && p->IsInWorld() && p->IsAlive() && !p->IsGameMaster();
    }

    uint64 Raw(Player const* p)
    {
        return p->GetGUID().GetRawValue();
    }

    // A pending Corruption gain (rule 11: registry callbacks only queue).
    struct Gain
    {
        ObjectGuid player;
        uint32 amount = 0;
        char const* why = "";
    };
    using GainQueue = std::vector<Gain>;

    // A `.dbtest` request, applied on the map thread.
    enum class Request : uint8
    {
        Corruption, Turn, Dream, Blades, Bonds, Meteor, Seep, Lash, Heir
    };

    struct TestRequest
    {
        Request what = Request::Dream;
        ObjectGuid player;
        uint32 value = 0;
    };

    class NightmareGrove;

    // `.dbtest diremaul grove` finds the running package by {instance id, Alzzin's guid} (map threads register, the
    // command reads: one lock; RB-78).
    using RunKey = std::pair<uint32, uint64>;

    std::mutex& RunningLock()
    {
        static std::mutex lock;
        return lock;
    }

    std::map<RunKey, NightmareGrove*>& Running()
    {
        static std::map<RunKey, NightmareGrove*> running;
        return running;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The package: one per armed pull (D4 owns it and destroys it after OnEnd)
    // ----------------------------------------------------------------------------------------------------------------
    class NightmareGrove final : public AlzzinHardMode
    {
    public:
        explicit NightmareGrove(AlzzinFight& fight) : _bounds(DireMaulAlzzin::AlzzinFloorBounds())
        {
            if (Creature* boss = fight.Boss())
            {
                _boss = boss->GetGUID();
                _key = { boss->GetInstanceId(), _boss.GetRawValue() };
            }
            std::lock_guard<std::mutex> guard(RunningLock());
            Running()[_key] = this;
            _state = "engaging";
        }

        ~NightmareGrove() override
        {
            Unregister();
        }

        // ---- the hooks ----------------------------------------------------------------------------------------------

        void OnEngage(AlzzinFight& fight) override
        {
            Creature* boss = fight.Boss();
            if (!boss)
                return;
            DungeonKit::TurnedSpec spec = DireMaulRework::TurnedTemplate("alzzin",
                [this](Player* p, DungeonKit::TurnedRelease why) { OnTurnedRelease(p, why); });
            spec.fightPlayers = [](Creature* owner) -> std::vector<Player*>
            {
                AlzzinFight* f = owner ? DireMaulAlzzin::FindAlzzinFight(owner->GetMap()) : nullptr;
                return f ? f->FightPlayers() : std::vector<Player*>();
            };
            _turned.Arm(boss, std::move(spec));

            _seepSet = Mechanic::ZoneSet(boss, BossMechanics::ZoneSets::Spec().Tick(Ms(Tune::kSeepTickMs)))
                .Damage(Tune::kSeepPct).TankDamage(Tune::kSeepPct).School(kSchoolFire).Spell(SPELL_FEL_SEEP)
                .Eligible(NotTurned()).Color(BossMechanics::Color::Green).Tag(TAG_FEL_SEEP)
                .OnHit(QueueOnHit(Tune::kStandPerSec, "seep")).NoCross().Handle();
            fight.Track(_seepSet);

            uint64 const now = fight.ClockMs();
            _dreamDue = now + Tune::kDreamFirstMs;
            _bladesDue = now + Tune::kBladesFirstMs;
            _engaged = true;
            std::vector<Player*> const players = fight.FightPlayers();
            for (Player* p : players)
                _meters.Set(Raw(p), 0, now);
            fight.Log("hardmode", Acore::StringFormat("grove armed players={} dream={}s blades={}s seep-set={}",
                players.size(), Tune::kDreamFirstMs / 1000, Tune::kBladesFirstMs / 1000, _seepSet ? 1 : 0));
        }

        void OnUpdate(AlzzinFight& fight, uint32 diff) override
        {
            Creature* boss = fight.Boss();
            if (!_engaged || !boss)
                return;
            _turned.Update(boss, diff);
            TakeRequests(fight);
            FlushGains(fight);

            _pollMs += diff;
            if (_pollMs >= Tune::kMeterPollMs)
            {
                _pollMs = 0;
                PollMeters(fight);
                UpdateDream(fight);
            }
            UpdateBlades(fight);
            if (PhaseTwoOn(fight.Phase()))
            {
                UpdateBonds(fight);
                UpdateMeteor(fight);
            }
            if (fight.Phase() == kPhaseHeir)
                UpdateHeir(fight);
            FlushGains(fight);

            _reassertMs += diff;
            if (_reassertMs >= Tune::kReassertMs)
            {
                _reassertMs = 0;
                Reassert(fight);
                PublishState(fight);
            }
        }

        std::vector<float> HealthThresholds() const override
        {
            return { Tune::kHeirPct };
        }

        void OnHealthPct(AlzzinFight& fight, float pct) override
        {
            if (pct > Tune::kHeirPct)
                return;
            bool const began = fight.BeginHeir();
            fight.Log("grove-heir", Acore::StringFormat("began={} dream-open={}", began ? 1 : 0, _dream ? 1 : 0));
        }

        void OnPhase(AlzzinFight& fight, uint32 phase) override
        {
            uint64 const now = fight.ClockMs();
            if (phase == kPhaseBreach)
            {
                _bondsDue = now + Tune::kBondsFirstMs;
                _meteorDue = now + Tune::kMeteorFirstMs;
            }
            else if (phase == kPhaseHeir)
            {
                _lashDue = now + Tune::kLashEveryMs;
                _drainDue = now + Tune::kHeirDrainEveryMs;
                if (!_bondsDue)
                    _bondsDue = now + Tune::kBondsFirstMs;
                if (!_meteorDue)
                    _meteorDue = now + Tune::kMeteorFirstMs;
            }
            fight.Log("grove-phase", Acore::StringFormat("phase={}", phase));
        }

        void OnHazardHit(AlzzinFight& /*fight*/, Player* player, Hazard kind) override
        {
            // Inside D4's registry OnHit: queue only.
            if (!player)
                return;
            switch (kind)
            {
                case Hazard::TendrilStand:
                    _gains->push_back({ player->GetGUID(), Tune::kStandPerSec, "tendril" });
                    break;
                case Hazard::WitherPulse:
                    _gains->push_back({ player->GetGUID(), Tune::kAvoidableHit, "wither" });
                    break;
                case Hazard::WolfRun:
                    _gains->push_back({ player->GetGUID(), Tune::kAvoidableHit, "run" });
                    break;
            }
        }

        void OnFelvinePulse(AlzzinFight& fight, uint32 tendrils) override
        {
            if (!tendrils)
                return;
            // D4's Pulse hits in-combat, non-Turned players; the same set gains.
            for (Player* p : fight.FightPlayers())
                if (Counts(p) && p->IsInCombat() && !IsTurned(p))
                    _gains->push_back({ p->GetGUID(), Tune::kPulsePerTendril * tendrils, "pulse" });
        }

        bool ShardAllowed(AlzzinFight& /*fight*/, Player* player) override
        {
            return player && DireMaulGrove::ShardAllowed(DireMaulRework::IsBotPlayer(player),
                _meters.Value(Raw(player)));
        }

        void OnShardTaken(AlzzinFight& /*fight*/, Player* player) override
        {
            if (player)
                _gains->push_back({ player->GetGUID(), Tune::kShardGain, "shard" });
        }

        void ConfigureShard(AlzzinFight& /*fight*/, GameObject* /*shard*/, MechanicRef& soak) override
        {
            BossMechanics::Ordering order;
            order.auraSpell = SPELL_CORRUPTION;
            order.ascending = true;
            order.capStacks = uint8(Tune::kShardBotCap + 1);    // a bot over 50 never claims
            soak.Order(order);
        }

        bool Pickable(AlzzinFight& /*fight*/, Player* player) override
        {
            return player && !IsTurned(player);
        }

        void OnEnd(AlzzinFight& fight, bool won) override
        {
            if (_ended)
                return;
            _ended = true;
            Creature* boss = fight.Boss();
            fight.Log("grove-end", Acore::StringFormat("won={} turned={} turns={} releases={} dreams={} seats={} "
                "blades={} severed={} bonds={} meteors={} lashes={} seeps={}", won ? 1 : 0, _turned.Count(), _turns,
                _releases, _dreams, _seats, _blades, _severed, _bondsCount, _meteors, _lashes, _seeps));
            if (boss)
                _turned.ReleaseAll(boss, DungeonKit::TurnedRelease::FightEnd);
            if (InstanceScript* instance = fight.Instance())
                for (uint32 spell : { uint32(SPELL_CORRUPTION), uint32(SPELL_SATYRS_GIFT),
                    uint32(SPELL_IRONBARKS_DREAM), uint32(SPELL_BONDS), uint32(SPELL_THORN_MARK) })
                    instance->DoRemoveAurasDueToSpellOnPlayers(spell);
            _gains->clear();
            _meters.Clear();
            _dream.reset();
            _bonds.reset();
            _meteor.reset();
            _bladesState = BladesState::Idle;
            _seepLooks.clear();
            _engaged = false;
            Unregister();
        }

        void DescribeExtra(AlzzinFight& /*fight*/, BossMechanics::Descriptor& d) override
        {
            // AZ14: a Turned player at the top of the DPS kill order (above D4's planting imp, 5).
            _turned.Describe(d, Tune::kTurnedKillPriority, BossMechanics::Who::Dps);
            for (uint32 entry : { uint32(NPC_DREAM_BLOOM), uint32(NPC_IRONBARK_VOICE), uint32(NPC_FEL_SEEP),
                uint32(NPC_FEL_METEOR) })
                d.ignores.push_back(BossMechanics::IgnoreEntry(entry));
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
        enum class BladesState : uint8
        {
            Idle, Marked, Locked
        };

        struct Dream
        {
            Position at;
            ObjectGuid bloom;
            uint64 endsMs = 0;
            uint32 seats = Tune::kDreamSeats;
            MechanicHandle soak;
        };

        struct Bonds
        {
            ObjectGuid anchor;              // the tank (or the first of the pair)
            ObjectGuid mover;               // the one who comes to him
            uint64 startMs = 0;
            uint64 tickDue = 0;
            uint32 ticks = 0;
            MechanicHandle stack;
        };

        struct Meteor
        {
            Position at;
            ObjectGuid stalker;
            uint64 impactMs = 0;
        };

        struct SeepLook
        {
            ObjectGuid stalker;
            uint64 untilMs = 0;
        };

        // ---- helpers ------------------------------------------------------------------------------------------------

        bool IsTurned(Player const* p) const
        {
            return p && (_turned.IsTurned(p) || p->IsCharmed() || p->HasAura(DireMaulRework::SPELL_KIT_TURNED));
        }

        static BossMechanics::Eligibility NotTurned()
        {
            BossMechanics::Eligibility e;
            e.excludeAuras = { DireMaulRework::SPELL_KIT_TURNED };
            e.playersOnly = true;
            return e;
        }

        std::function<void(Unit*)> QueueOnHit(uint32 amount, char const* why) const
        {
            std::weak_ptr<GainQueue> const weak = _gains;
            return [weak, amount, why](Unit* hit)
            {
                if (!hit || !hit->IsPlayer())
                    return;
                if (std::shared_ptr<GainQueue> const q = weak.lock())
                    q->push_back({ hit->GetGUID(), amount, why });
            };
        }

        Player* Find(AlzzinFight& fight, ObjectGuid guid)
        {
            Creature* boss = fight.Boss();
            return boss && guid ? ObjectAccessor::GetPlayer(*boss, guid) : nullptr;
        }

        // Living, non-Turned fight players (the targets of every pick of the package).
        std::vector<Player*> Candidates(AlzzinFight& fight)
        {
            std::vector<Player*> out;
            for (Player* p : fight.FightPlayers())
                if (Counts(p) && !IsTurned(p))
                    out.push_back(p);
            return out;
        }

        void Damage(AlzzinFight& fight, Unit* source, Player* target, uint32 spell, float pct)
        {
            Creature* boss = fight.Boss();
            if (!source || !target || !boss)
                return;
            int32 const amount = int32(fight.RefFlatOn(target, pct));
            if (amount <= 0)
                return;
            source->CastCustomSpell(target, spell, &amount, nullptr, nullptr, true, nullptr, nullptr,
                boss->GetGUID());
        }

        // ---- AZ11 the meter -----------------------------------------------------------------------------------------

        void FlushGains(AlzzinFight& fight)
        {
            if (_gains->empty())
                return;
            GainQueue gains;
            gains.swap(*_gains);
            uint64 const now = fight.ClockMs();
            for (Gain const& g : gains)
            {
                Player* p = Find(fight, g.player);
                if (!p || !p->IsInWorld())
                    continue;
                GainResult const r = _meters.Gain(Raw(p), g.amount, now);
                Apply(fight, p, r, g.why);
            }
        }

        void Apply(AlzzinFight& fight, Player* p, GainResult const& r, char const* why)
        {
            if (r.refused)
                return;
            if (r.after != r.before)
                SyncMeterAura(fight, p);
            if (r.seep)
                fight.Log("grove-seep-on", Acore::StringFormat("player={} why={} corruption={}", p->GetName(), why,
                    r.after));
            if (r.gift)
            {
                if (Creature* boss = fight.Boss())
                    boss->AddAura(SPELL_SATYRS_GIFT, p);
                fight.Log("grove-gift", Acore::StringFormat("player={} why={} corruption={}", p->GetName(), why,
                    r.after));
            }
            if (r.turn)
                TryTurn(fight, p, why);
        }

        void SyncMeterAura(AlzzinFight& fight, Player* p)
        {
            Creature* boss = fight.Boss();
            if (!boss || !p)
                return;
            uint32 const want = _meters.Value(Raw(p));
            uint32 const have = DungeonKit::Stacks(p, SPELL_CORRUPTION, boss->GetGUID());
            if (want != have || (want && !p->HasAura(SPELL_CORRUPTION)))
                DungeonKit::AddStacks(p, SPELL_CORRUPTION, int32(want) - int32(have), boss, Tune::kCorruptionMax);
        }

        void TryTurn(AlzzinFight& fight, Player* p, char const* why)
        {
            Creature* boss = fight.Boss();
            if (!boss || !Counts(p))
                return;
            DungeonKit::TurnResult const result = _turned.Turn(boss, p);
            if (result == DungeonKit::TurnResult::Turned || result == DungeonKit::TurnResult::AlreadyTurned)
            {
                _meters.SetTurned(Raw(p));
                p->RemoveAurasDueToSpell(SPELL_SATYRS_GIFT);
                SyncMeterAura(fight, p);
                if (result == DungeonKit::TurnResult::Turned)
                {
                    ++_turns;
                    fight.Say(DireMaulAlzzin::kSayTurned, p);
                }
            }
            fight.Log("grove-turn", Acore::StringFormat("player={} why={} result={}", p->GetName(), why,
                DungeonKit::kTurnResultNames[std::size_t(result)]));
        }

        void OnTurnedRelease(Player* p, DungeonKit::TurnedRelease why)
        {
            // The kit's poll or ReleaseAll: state only (the aura follows on the next reassert).
            if (!p || why == DungeonKit::TurnedRelease::FightEnd || _ended)
                return;
            _meters.Release(Raw(p), _lastClockMs);
            ++_releases;
            DungeonKit::LogMechanic(DireMaulRework::kLogDungeon, "alzzin", "grove-release",
                Acore::StringFormat("player={} why={} corruption={}", p->GetName(),
                DungeonKit::kTurnedReleaseNames[std::size_t(why)], Tune::kReleaseTo));
        }

        // Every 250 ms: the Gift's end and the Fel Seep patches.
        void PollMeters(AlzzinFight& fight)
        {
            uint64 const now = fight.ClockMs();
            _lastClockMs = now;
            for (uint64 raw : _meters.Players())
            {
                Player* p = Find(fight, ObjectGuid(raw));
                bool const hadGift = _meters.GiftActive(raw);
                GiftEnd const end = _meters.TickGift(raw, now);
                if (end != GiftEnd::None && p)
                {
                    fight.Log("grove-gift-end", Acore::StringFormat("player={} cleansed={} corruption={}",
                        p->GetName(), end == GiftEnd::Cleansed ? 1 : 0, _meters.Value(raw)));
                    if (end == GiftEnd::Jump)
                    {
                        SyncMeterAura(fight, p);
                        TryTurn(fight, p, "gift");
                    }
                    else if (hadGift && _meters.GiftActive(raw))
                        if (Creature* boss = fight.Boss())
                            boss->AddAura(SPELL_SATYRS_GIFT, p);    // still at 66 or more: a new Gift
                }
                if (_meters.SeepDue(raw, now) && Counts(p) && !IsTurned(p))
                    DropSeep(fight, p->GetPosition(), p->GetName());
            }
            // The look stalkers past their life (they also despawn on their own timer).
            _seepLooks.erase(std::remove_if(_seepLooks.begin(), _seepLooks.end(),
                [now](SeepLook const& s) { return now >= s.untilMs; }), _seepLooks.end());
        }

        // Rule 25: every second, each fight player's meter aura, the Gift's buff, and a turn that did not land.
        void Reassert(AlzzinFight& fight)
        {
            Creature* boss = fight.Boss();
            if (!boss)
                return;
            for (Player* p : fight.FightPlayers())
            {
                if (!p || !p->IsInWorld())
                    continue;
                uint64 const raw = Raw(p);
                if (!_meters.Find(raw))
                    _meters.Set(raw, 0, fight.ClockMs());   // a late joiner (a battle rez from outside)
                if (!p->IsAlive())
                    continue;
                SyncMeterAura(fight, p);
                Meter const* m = _meters.Find(raw);
                if (m && m->giftUntilMs && !p->HasAura(SPELL_SATYRS_GIFT) && m->giftUntilMs > fight.ClockMs() + 1000)
                    if (Aura* a = boss->AddAura(SPELL_SATYRS_GIFT, p))
                        a->SetDuration(int32(m->giftUntilMs - fight.ClockMs()));
                if (m && m->value >= Tune::kTurnAt && !m->turned && !IsTurned(p))
                    TryTurn(fight, p, "retry");
                else if (m && m->turned && !IsTurned(p))
                    _meters.Release(raw, fight.ClockMs());  // the kit lost the charm without a callback
            }
        }

        // ---- AZ12 Fel Seep ------------------------------------------------------------------------------------------

        void DropSeep(AlzzinFight& fight, Position const& where, std::string const& who)
        {
            Creature* boss = fight.Boss();
            if (!boss || !_seepSet)
                return;
            Position const at = At(boss, Plane(where));
            uint32 const circle = Mechanic::ZoneSetAdd(boss, _seepSet, at, Tune::kSeepRadiusYd, Ms(Tune::kSeepWarnMs),
                Ms(Tune::kSeepLifeMs));
            ++_seeps;
            if (_seepLooks.size() < Tune::kSeepLookCeiling)
                if (Creature* look = fight.Summon(NPC_FEL_SEEP, at, Tune::kSeepWarnMs + Tune::kSeepLifeMs))
                {
                    look->CastSpell(look, SPELL_FEL_SEEP_LOOK, true);
                    _seepLooks.push_back({ look->GetGUID(), fight.ClockMs() + Tune::kSeepWarnMs + Tune::kSeepLifeMs });
                }
            fight.Log("grove-seep", Acore::StringFormat("player={} n={} circle={} looks={}", who, _seeps, circle,
                _seepLooks.size()));
        }

        // ---- AZ15 Ironbark's Dream ----------------------------------------------------------------------------------

        void UpdateDream(AlzzinFight& fight)
        {
            uint64 const now = fight.ClockMs();
            if (_dream)
            {
                SeatDream(fight);
                if (_dream && (now >= _dream->endsMs || !_dream->seats))
                    CloseDream(fight, _dream->seats ? "faded" : "full");
            }
            if (!_dream && DreamsRun(fight.Phase()) && now >= _dreamDue)
                OpenDream(fight, "timer");
        }

        bool OpenDream(AlzzinFight& fight, char const* why)
        {
            Creature* boss = fight.Boss();
            if (!boss)
                return false;
            uint64 const now = fight.ClockMs();
            std::optional<Position> spot = fight.PickClearSpot(boss->GetPosition(), Tune::kDreamMinFromBossYd,
                Tune::kDreamMaxFromBossYd, Tune::kDreamRadiusYd, Tune::kDreamTendrilPadYd);
            if (!spot)
                spot = fight.PickClearSpot(boss->GetPosition(), 0.f, Tune::kDreamMaxFromBossYd, Tune::kDreamRadiusYd,
                    0.f);
            if (!spot)
            {
                _dreamDue = now + Tune::kDreamRetryMs;
                fight.Log("grove-dream-refused", "no clear spot");
                return false;
            }
            Creature* bloom = fight.Summon(NPC_DREAM_BLOOM, *spot, Tune::kDreamLifeMs);
            if (!bloom)
            {
                _dreamDue = now + Tune::kDreamRetryMs;
                fight.Log("grove-dream-refused", "summon");
                return false;
            }
            if (Creature* voice = fight.Summon(NPC_IRONBARK_VOICE, *spot, Tune::kVoiceLifeMs))
                sCreatureTextMgr->SendChat(voice, kSayIronbarkDream);
            _dream = Dream{};
            _dream->at = *spot;
            _dream->bloom = bloom->GetGUID();
            _dream->endsMs = now + Tune::kDreamLifeMs;
            ++_dreams;
            RegisterDreamSoak(fight);
            _dreamDue = now + Tune::kDreamEveryMs;
            fight.Log("grove-dream", Acore::StringFormat("n={} why={} at=({:.1f}, {:.1f}) seats={}", _dreams, why,
                spot->GetPositionX(), spot->GetPositionY(), _dream->seats));
            return true;
        }

        // The bots' Soak for the seats left (most Corruption first; Turned and warded players never claim).
        void RegisterDreamSoak(AlzzinFight& fight)
        {
            Creature* boss = fight.Boss();
            if (!boss || !_dream)
                return;
            if (_dream->soak)
                Mechanic::Cancel(boss, _dream->soak);
            uint64 const now = fight.ClockMs();
            uint64 const left = _dream->endsMs > now ? _dream->endsMs - now : 0;
            if (!_dream->seats || left < Tune::kDreamPollMs)
                return;
            BossMechanics::Eligibility who;
            who.excludeAuras = { DireMaulRework::SPELL_KIT_TURNED, SPELL_IRONBARKS_DREAM };
            who.playersOnly = true;
            BossMechanics::Ordering order;
            order.auraSpell = SPELL_CORRUPTION;
            order.ascending = false;
            order.minStacks = 1;                // a clean player leaves the seat to someone who needs it
            MechanicRef ref = Mechanic::Soak(boss, BossMechanics::Anchor(_dream->at), Tune::kDreamRadiusYd,
                uint8(_dream->seats), Ms(left));
            ref.Eligible(who).Order(order).MissedSoak(BossMechanics::MissedSoakMode::Never)
                .Color(BossMechanics::Color::Green).Tag(TAG_DREAM).Within(_bounds);
            _dream->soak = ref.Handle();
            fight.Track(_dream->soak);
        }

        // Every 250 ms: a player with Corruption inside the bloom takes a seat (most Corruption first).
        void SeatDream(AlzzinFight& fight)
        {
            uint64 const now = fight.ClockMs();
            std::vector<Player*> inside;
            for (Player* p : Candidates(fight))
            {
                uint64 const raw = Raw(p);
                if (!_meters.Value(raw) || _meters.Warded(raw, now))
                    continue;
                if (DungeonKit::Distance(Plane(p->GetPosition()), Plane(_dream->at)) > Tune::kDreamRadiusYd
                    || std::fabs(p->GetPositionZ() - _dream->at.GetPositionZ()) > Tune::kDreamZBandYd)
                    continue;
                inside.push_back(p);
            }
            if (inside.empty())
                return;
            std::stable_sort(inside.begin(), inside.end(), [this](Player* a, Player* b)
            {
                return _meters.Value(Raw(a)) > _meters.Value(Raw(b));
            });
            bool seated = false;
            for (Player* p : inside)
            {
                if (!_dream->seats)
                    break;
                uint32 const before = _meters.Value(Raw(p));
                bool const gift = _meters.GiftActive(Raw(p));
                _meters.Cleanse(Raw(p), now);
                if (Creature* boss = fight.Boss())
                    boss->AddAura(SPELL_IRONBARKS_DREAM, p);
                SyncMeterAura(fight, p);
                --_dream->seats;
                ++_seats;
                seated = true;
                fight.Log("grove-seat", Acore::StringFormat("player={} corruption={} gift-cleansed={} seats-left={}",
                    p->GetName(), before, gift ? 1 : 0, _dream->seats));
            }
            if (seated)
                RegisterDreamSoak(fight);
        }

        void CloseDream(AlzzinFight& fight, char const* why)
        {
            Creature* boss = fight.Boss();
            if (!_dream)
                return;
            if (boss && _dream->soak)
                Mechanic::Cancel(boss, _dream->soak);
            if (boss)
                if (Creature* bloom = ObjectAccessor::GetCreature(*boss, _dream->bloom))
                    bloom->DespawnOrUnsummon();
            fight.Log("grove-dream-end", Acore::StringFormat("why={} seats-left={}", why, _dream->seats));
            _dream.reset();
        }

        // ---- AZ16 Thorn Blades --------------------------------------------------------------------------------------

        void UpdateBlades(AlzzinFight& fight)
        {
            uint64 const now = fight.ClockMs();
            switch (_bladesState)
            {
                case BladesState::Idle:
                    if (now >= _bladesDue)
                        MarkBlades(fight, "timer");
                    break;
                case BladesState::Marked:
                    if (now >= _bladesAt)
                        LockBlades(fight);
                    break;
                case BladesState::Locked:
                    if (now >= _bladesAt)
                        EruptBlades(fight);
                    break;
            }
        }

        bool MarkBlades(AlzzinFight& fight, char const* why)
        {
            Creature* boss = fight.Boss();
            uint64 const now = fight.ClockMs();
            _bladesDue = now + Tune::kBladesEveryMs;
            std::vector<Player*> pool = Candidates(fight);
            if (!boss || pool.empty())
            {
                fight.Log("grove-blades-skip", "no player");
                return false;
            }
            _bladesPair.clear();
            for (uint32 i = 0; i < 2 && !pool.empty(); ++i)
            {
                std::size_t const k = RandBelow(pool.size());
                _bladesPair.push_back(pool[k]->GetGUID());
                pool.erase(pool.begin() + std::ptrdiff_t(k));
            }
            GuidSet pair;
            std::string names;
            for (ObjectGuid g : _bladesPair)
                if (Player* p = Find(fight, g))
                {
                    pair.insert(g);
                    boss->AddAura(SPELL_THORN_MARK, p);
                    names += (names.empty() ? "" : ",") + p->GetName();
                }
            MechanicRef hold = Mechanic::HoldStill(boss, pair, Ms(Tune::kBladesMarkMs), Ms(0));
            hold.Tag(TAG_BLADES_HOLD);
            fight.Track(hold.Handle());
            _bladesState = BladesState::Marked;
            _bladesAt = now + Tune::kBladesMarkMs;
            ++_blades;
            fight.Log("grove-blades-mark", Acore::StringFormat("n={} why={} pair={}", _blades, why, names));
            return true;
        }

        void LockBlades(AlzzinFight& fight)
        {
            Creature* boss = fight.Boss();
            std::vector<Vec2> ends;
            for (ObjectGuid g : _bladesPair)
                if (Player* p = Find(fight, g); Counts(p))
                    ends.push_back(Plane(p->GetPosition()));
            if (!boss || ends.empty())
            {
                _bladesState = BladesState::Idle;
                fight.Log("grove-blades-skip", "pair lost");
                return;
            }
            Vec2 const a = ends[0];
            Vec2 const b = ends.size() > 1 ? ends[1] : ends[0];
            Segment const s = BladeLine(a, b, Tune::kBladesPastYd, Rand01() * DungeonKit::kTwoPi);
            _bladesFrom = At(boss, s.from);
            _bladesTo = At(boss, s.to);
            MechanicRef line = Mechanic::Line(boss, BossMechanics::Anchor(_bladesFrom),
                BossMechanics::Anchor(_bladesTo), Tune::kBladesWidthYd, Ms(Tune::kBladesLockMs));
            line.Damage(Tune::kBladesPct).TankDamage(Tune::kBladesPct).School(kSchoolPhysical)
                .Spell(SPELL_THORN_BLADES).Eligible(NotTurned()).Color(BossMechanics::Color::Red).Tag(TAG_BLADES)
                .OnHit(QueueOnHit(Tune::kAvoidableHit, "blades")).Within(_bounds);
            fight.Track(line.Handle());
            _bladesState = BladesState::Locked;
            _bladesAt = fight.ClockMs() + Tune::kBladesLockMs;
            fight.Log("grove-blades-lock", Acore::StringFormat("from=({:.1f}, {:.1f}) to=({:.1f}, {:.1f}) ends={}",
                s.from.x, s.from.y, s.to.x, s.to.y, ends.size()));
        }

        void EruptBlades(AlzzinFight& fight)
        {
            // The registry's Line resolves the damage at this moment; the severing is the package's (rule 11).
            uint32 const cut = fight.SeverTendrilsOnLine(_bladesFrom, _bladesTo, Tune::kBladesWidthYd / 2.f,
                "blades");
            _severed += cut;
            _bladesState = BladesState::Idle;
            _bladesPair.clear();
            fight.Log("grove-blades", Acore::StringFormat("severed={} tendrils-left={}", cut, fight.TendrilCount()));
        }

        // ---- AZ17 Bonds of the Vine ---------------------------------------------------------------------------------

        void UpdateBonds(AlzzinFight& fight)
        {
            uint64 const now = fight.ClockMs();
            if (_bondsDue && now >= _bondsDue)
            {
                _bondsDue = now + Tune::kBondsEveryMs;
                if (_bonds)
                    EndBonds(fight, "replaced");
                StartBonds(fight, "timer");
            }
            if (!_bonds)
                return;
            Player* anchor = Find(fight, _bonds->anchor);
            Player* mover = Find(fight, _bonds->mover);
            if (!Counts(anchor) || !Counts(mover) || IsTurned(anchor) || IsTurned(mover))
            {
                EndBonds(fight, "lost");
                return;
            }
            if (now >= _bonds->startMs + Tune::kBondsMaxMs)
            {
                EndBonds(fight, "expired");
                return;
            }
            float const d = DungeonKit::Distance(Plane(anchor->GetPosition()), Plane(mover->GetPosition()));
            if (d <= Tune::kBondsRangeYd)
            {
                EndBonds(fight, "met");
                return;
            }
            if (now < _bonds->tickDue)
                return;
            _bonds->tickDue = now + Tune::kBondsTickMs;
            ++_bonds->ticks;
            for (Player* p : { anchor, mover })
            {
                Damage(fight, fight.Boss(), p, SPELL_BONDS_DAMAGE, Tune::kBondsPct);
                _gains->push_back({ p->GetGUID(), Tune::kBondsPerSec, "bonds" });
            }
        }

        bool StartBonds(AlzzinFight& fight, char const* why)
        {
            Creature* boss = fight.Boss();
            std::vector<Player*> pool = Candidates(fight);
            if (!boss || pool.size() < 2)
            {
                fight.Log("grove-bonds-skip", Acore::StringFormat("players={}", pool.size()));
                return false;
            }
            Player* tank = boss->GetVictim() ? boss->GetVictim()->ToPlayer() : nullptr;
            if (tank && std::find(pool.begin(), pool.end(), tank) == pool.end())
                tank = nullptr;
            // AZ17: two random players, the tank included (R-1-E MINOR-7: never the tank by default).
            Player* a = pool[RandBelow(pool.size())];
            pool.erase(std::remove(pool.begin(), pool.end(), a), pool.end());
            Player* b = pool[RandBelow(pool.size())];
            // The tank anchors when picked ("the other comes to him"); else the first pick.
            bool const swap = BondsAnchor(a == tank, b == tank) == 1;
            Player* anchor = swap ? b : a;
            Player* mover = swap ? a : b;
            uint64 const now = fight.ClockMs();
            _bonds = Bonds{};
            _bonds->anchor = anchor->GetGUID();
            _bonds->mover = mover->GetGUID();
            _bonds->startMs = now;
            _bonds->tickDue = now + Tune::kBondsGraceMs;
            boss->AddAura(SPELL_BONDS, anchor);
            boss->AddAura(SPELL_BONDS, mover);
            BossMechanics::Eligibility partner;
            partner.carriers.insert(mover->GetGUID());
            partner.playersOnly = true;
            MechanicRef ref = Mechanic::Stack(boss, BossMechanics::Anchor(static_cast<Unit const*>(anchor)),
                Tune::kBondsRangeYd, Ms(Tune::kBondsGraceMs));
            ref.AnchorOn(anchor).Eligible(partner).Persistent(Ms(Tune::kBondsMaxMs), Ms(Tune::kBondsTickMs))
                .Color(BossMechanics::Color::Green).Tag(TAG_BONDS).Within(_bounds);
            _bonds->stack = ref.Handle();
            fight.Track(_bonds->stack);
            ++_bondsCount;
            fight.Log("grove-bonds", Acore::StringFormat("n={} why={} anchor={} mover={} tank={}", _bondsCount, why,
                anchor->GetName(), mover->GetName(), (a == tank || b == tank) ? 1 : 0));
            return true;
        }

        void EndBonds(AlzzinFight& fight, char const* why)
        {
            if (!_bonds)
                return;
            Creature* boss = fight.Boss();
            if (boss && _bonds->stack)
                Mechanic::Cancel(boss, _bonds->stack);
            for (ObjectGuid g : { _bonds->anchor, _bonds->mover })
                if (Player* p = Find(fight, g))
                    p->RemoveAurasDueToSpell(SPELL_BONDS);
            fight.Log("grove-bonds-end", Acore::StringFormat("why={} ticks={}", why, _bonds->ticks));
            _bonds.reset();
        }

        // ---- AZ18 Fel Meteor ----------------------------------------------------------------------------------------

        void UpdateMeteor(AlzzinFight& fight)
        {
            uint64 const now = fight.ClockMs();
            if (_meteor && now >= _meteor->impactMs)
                ImpactMeteor(fight);
            if (!_meteor && _meteorDue && now >= _meteorDue)
                DropMeteor(fight, "timer", nullptr);
        }

        bool DropMeteor(AlzzinFight& fight, char const* why, Player* on)
        {
            Creature* boss = fight.Boss();
            uint64 const now = fight.ClockMs();
            _meteorDue = now + Tune::kMeteorEveryMs;
            std::vector<Player*> const pool = Candidates(fight);
            if (!on && !pool.empty())
                on = pool[RandBelow(pool.size())];
            if (!boss || !on)
            {
                fight.Log("grove-meteor-skip", "no player");
                return false;
            }
            Position const at = At(boss, Plane(on->GetPosition()));
            _meteor = Meteor{};
            _meteor->at = at;
            _meteor->impactMs = now + Tune::kMeteorWarnMs;
            if (Creature* stalker = fight.Summon(NPC_FEL_METEOR, at, Tune::kMeteorWarnMs + 3000))
                _meteor->stalker = stalker->GetGUID();
            BossMechanics::Eligibility who = NotTurned();
            BossMechanics::Ordering order;
            order.auraSpell = SPELL_CORRUPTION;
            order.ascending = true;
            MechanicRef ref = Mechanic::Soak(boss, BossMechanics::Anchor(at), Tune::kMeteorRadiusYd,
                Tune::kMeteorBotSoakers, Ms(Tune::kMeteorWarnMs));
            ref.Eligible(who).Order(order).MissedSoak(BossMechanics::MissedSoakMode::Never)
                .Color(BossMechanics::Color::Orange).Tag(TAG_METEOR).Within(_bounds);
            fight.Track(ref.Handle());
            ++_meteors;
            fight.Log("grove-meteor", Acore::StringFormat("n={} why={} on={} at=({:.1f}, {:.1f})", _meteors, why,
                on->GetName(), at.GetPositionX(), at.GetPositionY()));
            return true;
        }

        void ImpactMeteor(AlzzinFight& fight)
        {
            Creature* boss = fight.Boss();
            Meteor const m = *_meteor;
            _meteor.reset();
            if (!boss)
                return;
            if (Creature* stalker = ObjectAccessor::GetCreature(*boss, m.stalker))
                stalker->CastSpell(stalker, SPELL_METEOR_LOOK, true);
            std::vector<Player*> inside;
            std::vector<Player*> everyone;
            for (Player* p : Candidates(fight))
            {
                if (p->IsInCombat())
                    everyone.push_back(p);
                if (DungeonKit::Distance(Plane(p->GetPosition()), Plane(m.at)) <= Tune::kMeteorRadiusYd
                    && std::fabs(p->GetPositionZ() - m.at.GetPositionZ()) <= Tune::kMeteorZBandYd)
                    inside.push_back(p);
            }
            MeteorShare const share = MeteorSplit(uint32(inside.size()));
            for (Player* p : share.unsoaked ? everyone : inside)
            {
                Damage(fight, boss, p, SPELL_FEL_METEOR, share.pct);
                if (share.corruption)
                    _gains->push_back({ p->GetGUID(), share.corruption, "meteor" });
            }
            fight.Log("grove-meteor-impact", Acore::StringFormat("soakers={} pct={:.0f} corruption={} unsoaked={}",
                inside.size(), share.pct, share.corruption, share.unsoaked ? 1 : 0));
        }

        // ---- AZ19 the Heir ------------------------------------------------------------------------------------------

        void UpdateHeir(AlzzinFight& fight)
        {
            uint64 const now = fight.ClockMs();
            if (_lashDue && now >= _lashDue)
            {
                _lashDue = DireMaulAlzzin::NextDue(_lashDue, Tune::kLashEveryMs, now);
                Lash(fight);
            }
            if (_drainDue && now >= _drainDue)
            {
                _drainDue = DireMaulAlzzin::NextDue(_drainDue, Tune::kHeirDrainEveryMs, now);
                for (Player* p : Candidates(fight))
                    _gains->push_back({ p->GetGUID(), Tune::kHeirDrainPerSec, "drain" });
            }
        }

        void Lash(AlzzinFight& fight)
        {
            Creature* boss = fight.Boss();
            std::vector<Player*> const pool = Candidates(fight);
            if (!boss || pool.empty())
                return;
            std::vector<Vec2> points;
            points.reserve(pool.size());
            for (Player* p : pool)
                points.push_back(Plane(p->GetPosition()));
            uint32 hits = 0;
            for (TendrilInfo const& t : fight.Tendrils())
            {
                std::optional<std::size_t> const i = NearestIndex(Plane(t.to), points);
                if (!i)
                    continue;
                Player* p = pool[*i];
                Unit* source = ObjectAccessor::GetCreature(*boss, t.node);
                if (!source || !source->IsAlive())
                    source = boss;
                Damage(fight, source, p, SPELL_LASH, Tune::kLashPct);
                _gains->push_back({ p->GetGUID(), Tune::kLashGain, "lash" });
                ++hits;
            }
            _lashes += hits;
            if (hits)
                fight.Log("grove-lash", Acore::StringFormat("tendrils={} hits={}", fight.TendrilCount(), hits));
        }

        // ---- `.dbtest` ----------------------------------------------------------------------------------------------

        void TakeRequests(AlzzinFight& fight)
        {
            std::vector<TestRequest> requests;
            {
                std::lock_guard<std::mutex> guard(RunningLock());
                requests.swap(_requests);
            }
            uint64 const now = fight.ClockMs();
            for (TestRequest const& r : requests)
            {
                Player* p = Find(fight, r.player);
                switch (r.what)
                {
                    case Request::Corruption:
                        if (p)
                            Apply(fight, p, _meters.Set(Raw(p), r.value, now), "dbtest");
                        break;
                    case Request::Turn:
                        if (p)
                        {
                            _meters.Set(Raw(p), Tune::kTurnAt, now);
                            SyncMeterAura(fight, p);
                            TryTurn(fight, p, "dbtest");
                        }
                        break;
                    case Request::Dream:
                        if (_dream)
                            CloseDream(fight, "dbtest");
                        OpenDream(fight, "dbtest");
                        break;
                    case Request::Blades:
                        if (_bladesState == BladesState::Idle)
                            MarkBlades(fight, "dbtest");
                        break;
                    case Request::Bonds:
                        if (_bonds)
                            EndBonds(fight, "dbtest");
                        StartBonds(fight, "dbtest");
                        break;
                    case Request::Meteor:
                        if (!_meteor)
                            DropMeteor(fight, "dbtest", Counts(p) ? p : nullptr);
                        break;
                    case Request::Seep:
                        if (Counts(p))
                            DropSeep(fight, p->GetPosition(), p->GetName());
                        break;
                    case Request::Lash:
                        Lash(fight);
                        break;
                    case Request::Heir:
                        OnHealthPct(fight, Tune::kHeirPct);
                        break;
                }
                fight.Log("grove-dbtest", Acore::StringFormat("request={}", uint32(r.what)));
            }
        }

        void PublishState(AlzzinFight& fight)
        {
            std::string meters;
            for (Player* p : fight.FightPlayers())
            {
                Meter const* m = p ? _meters.Find(Raw(p)) : nullptr;
                if (!m)
                    continue;
                meters += Acore::StringFormat(" {}={}{}{}{}", p->GetName(), m->value, m->turned ? "T" : "",
                    m->giftUntilMs ? "G" : "", _meters.Warded(Raw(p), fight.ClockMs()) ? "W" : "");
            }
            std::string s = Acore::StringFormat("phase={} t={}s turned={} dream={} blades={} bonds={} meteor={} "
                "seep-looks={} next: dream={}s blades={}s bonds={}s meteor={}s | corruption:{}", fight.Phase(),
                fight.ClockMs() / 1000, _turned.Count(), _dream ? _dream->seats : 0, uint32(_bladesState),
                _bonds ? 1 : 0, _meteor ? 1 : 0, _seepLooks.size(), Due(fight, _dreamDue), Due(fight, _bladesDue),
                Due(fight, _bondsDue), Due(fight, _meteorDue), meters.empty() ? " none" : meters);
            std::lock_guard<std::mutex> guard(RunningLock());
            _state = std::move(s);
        }

        static int64 Due(AlzzinFight& fight, uint64 due)
        {
            return due ? (int64(due) - int64(fight.ClockMs())) / 1000 : -1;
        }

        void Unregister()
        {
            std::lock_guard<std::mutex> guard(RunningLock());
            auto it = Running().find(_key);
            if (it != Running().end() && it->second == this)
                Running().erase(it);
        }

        BossMechanics::SpotBounds const _bounds;
        ObjectGuid _boss;
        RunKey _key{ 0, 0 };
        DungeonKit::TurnedSet _turned;
        Meters _meters;
        std::shared_ptr<GainQueue> _gains = std::make_shared<GainQueue>();
        std::vector<TestRequest> _requests;     // under RunningLock
        std::string _state;                     // under RunningLock
        MechanicHandle _seepSet;
        std::vector<SeepLook> _seepLooks;
        std::optional<Dream> _dream;
        std::optional<Bonds> _bonds;
        std::optional<Meteor> _meteor;
        std::vector<ObjectGuid> _bladesPair;
        BladesState _bladesState = BladesState::Idle;
        Position _bladesFrom;
        Position _bladesTo;
        uint64 _bladesAt = 0;
        uint64 _dreamDue = 0;
        uint64 _bladesDue = 0;
        uint64 _bondsDue = 0;
        uint64 _meteorDue = 0;
        uint64 _lashDue = 0;
        uint64 _drainDue = 0;
        uint64 _lastClockMs = 0;
        uint32 _pollMs = 0;
        uint32 _reassertMs = 0;
        uint32 _turns = 0;
        uint32 _releases = 0;
        uint32 _dreams = 0;
        uint32 _seats = 0;
        uint32 _blades = 0;
        uint32 _severed = 0;
        uint32 _bondsCount = 0;
        uint32 _meteors = 0;
        uint32 _lashes = 0;
        uint32 _seeps = 0;
        bool _engaged = false;
        bool _ended = false;
    };

    // ----------------------------------------------------------------------------------------------------------------
    // `.dbtest diremaul grove <subcommand>`
    // ----------------------------------------------------------------------------------------------------------------

    char constexpr kNotRunning[] = "The Nightmare Grove is not running (an armed heroic pull of Alzzin).";

    // Queues `r` on the running package of the Alzzin near the GM; false (with an error) when none runs.
    bool Send(ChatHandler* handler, TestRequest r, char const* what)
    {
        if (!DireMaulTest::RequireDireMaul(handler))
            return false;
        Creature* boss = DireMaulTest::FindBoss(handler, DireMaulRework::NPC_ALZZIN);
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
        handler->PSendSysMessage("grove: {} (queued for the next update).", what);
        return true;
    }

    Player* Selected(ChatHandler* handler)
    {
        Player* p = handler->getSelectedPlayer();
        if (!p)
            handler->SendErrorMessage("Select a player.");
        return p;
    }

    bool HandleState(ChatHandler* handler)
    {
        if (!DireMaulTest::RequireDireMaul(handler))
            return false;
        Creature* boss = DireMaulTest::FindBoss(handler, DireMaulRework::NPC_ALZZIN);
        if (!boss)
            return false;
        AlzzinFight* fight = DireMaulAlzzin::FindAlzzinFight(boss->GetMap());
        handler->PSendSysMessage("grove: registered={} heroic={} engaged={} hardmode={}",
            DireMaulAlzzin::AlzzinHardModeRegistered() ? 1 : 0, DungeonKit::IsHeroicMap(boss) ? 1 : 0, fight ? 1 : 0,
            fight && fight->HardMode() ? 1 : 0);
        std::lock_guard<std::mutex> guard(RunningLock());
        auto it = Running().find({ boss->GetInstanceId(), boss->GetGUID().GetRawValue() });
        handler->PSendSysMessage("grove: {}", it == Running().end() ? std::string(kNotRunning)
            : it->second->StateLocked());
        return true;
    }

    bool HandleCorruption(ChatHandler* handler, uint32 value)
    {
        Player* p = Selected(handler);
        return p && Send(handler, { Request::Corruption, p->GetGUID(), std::min(value, Tune::kCorruptionMax) },
            "the selected player's Corruption set (AZ11)");
    }

    bool HandleTurn(ChatHandler* handler)
    {
        Player* p = Selected(handler);
        return p && Send(handler, { Request::Turn, p->GetGUID(), 0 }, "the selected player at 100 and Turned (AZ14)");
    }

    bool HandleDream(ChatHandler* handler)
    {
        return Send(handler, { Request::Dream, ObjectGuid::Empty, 0 }, "Ironbark's Dream now (AZ15)");
    }

    bool HandleBlades(ChatHandler* handler)
    {
        return Send(handler, { Request::Blades, ObjectGuid::Empty, 0 }, "Thorn Blades now (AZ16)");
    }

    bool HandleBonds(ChatHandler* handler)
    {
        return Send(handler, { Request::Bonds, ObjectGuid::Empty, 0 }, "Bonds of the Vine now (AZ17)");
    }

    bool HandleMeteor(ChatHandler* handler)
    {
        Player* p = handler->getSelectedPlayer();
        return Send(handler, { Request::Meteor, p ? p->GetGUID() : ObjectGuid::Empty, 0 },
            "a Fel Meteor now (AZ18; on the selected player, else a random one)");
    }

    bool HandleSeep(ChatHandler* handler)
    {
        Player* p = Selected(handler);
        return p && Send(handler, { Request::Seep, p->GetGUID(), 0 }, "a Fel Seep patch under the player (AZ12)");
    }

    bool HandleLash(ChatHandler* handler)
    {
        return Send(handler, { Request::Lash, ObjectGuid::Empty, 0 }, "one Lash from every tendril (AZ19)");
    }

    bool HandleHeir(ChatHandler* handler)
    {
        return Send(handler, { Request::Heir, ObjectGuid::Empty, 0 }, "the Heir now (AZ19, BeginHeir)");
    }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "state",      HandleState,      SEC_GAMEMASTER, Console::No },
            { "corruption", HandleCorruption, SEC_GAMEMASTER, Console::No },
            { "turn",       HandleTurn,       SEC_GAMEMASTER, Console::No },
            { "dream",      HandleDream,      SEC_GAMEMASTER, Console::No },
            { "blades",     HandleBlades,     SEC_GAMEMASTER, Console::No },
            { "bonds",      HandleBonds,      SEC_GAMEMASTER, Console::No },
            { "meteor",     HandleMeteor,     SEC_GAMEMASTER, Console::No },
            { "seep",       HandleSeep,       SEC_GAMEMASTER, Console::No },
            { "lash",       HandleLash,       SEC_GAMEMASTER, Console::No },
            { "heir",       HandleHeir,       SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_alzzin_hard_mode()
{
    // The package for every armed pull (D4 asks only at a heroic pull with the East flag; checked again here).
    DireMaulAlzzin::RegisterAlzzinHardMode([](AlzzinFight& fight) -> std::unique_ptr<AlzzinHardMode>
    {
        if (!fight.Boss() || !fight.Heroic() || !fight.HardMode())
            return nullptr;
        return std::make_unique<NightmareGrove>(fight);
    });
    // "alzzin" is D4's key (RegisterBoss refuses a duplicate): the hard mode's table is "grove".
    DireMaulTest::RegisterBoss("grove", TestCommands());
}
