/*
 * mod-dungeon-bosses, Molten Core D3: Gehennas and his two Flamewakers (docs/dungeons/molten-core-gehennas-rework.md;
 * HANDOFF 3.5, 3.6, 3.7, 3.12; the numbers and the clock are GehennasLogic.h). McRaidBossAI (MoltenCoreKit.h) does the
 * health per player, the pull, evade and kill lines, the reset, the carried brands and the embers.
 *
 *   N1 the curse     a stack on everyone every 6 s, 10 at most (the shared HealingCurse; it never expires in a fight)
 *   N2 Rain of Fire  a 10 yd circle where a random player stands, 2 s of warning, four ticks
 *   N3 the volley    1 per 5 players and his tank
 *   N4 the Fists     a Flamewaker's 3 s windup, 8 yd round it, and a 2 s stun
 *   N5 Sunder Armor  on whoever holds a Flamewaker; the tanks trade at five (DecideSwap, swap events)
 *   H1 to H4         heroic: the Drought, its Firestorm, the rush, the Gathering dark (PhaseAt)
 *
 * The fire is a hazard and the cure. Every Rain and every Fist is therefore registered twice while the cure is open:
 * a Zone for the players under 5 stacks (the red circle; the registry deals the hit, their bots stay out) and a Soak
 * without a telegraph for the players at 5 or more (their bots walk in, half the raid at a time; this file deals the
 * same hit). Between them a player is hit once. In a Drought nothing burns off: each fire is one Zone for everyone, and
 * the fires that are alight when a Drought begins or ends are registered anew, on the same ticks (Register).
 *
 * Every circle is a mechanic of its own instead of one ZoneSet: each has its own four ticks and an 8 s life, and at
 * most 12 Rains burn at once (a Drought at 40 players).
 *
 * This fight's own fire burns 3 stacks a hit, any other Fire 1: the shared curse takes one for each hit it counts, and
 * Burned takes the other two for the hits noted here (OwedStacks).
 *
 * The Flamewakers' Fists and Sunders run on Gehennas's clock and under his encounter; their own script
 * (npc_mcore_flamewaker) swings, casts the stock Strike and pulls him. They do not come back in a fight (ruling 30);
 * a reset raises them.
 */

#include "ArenaGuard.h"
#include "BrandsLogic.h"
#include "Chat.h"
#include "ChatCommand.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitLink.h"
#include "GehennasLogic.h"
#include "Map.h"
#include "MoltenCoreKit.h"
#include "MoltenCoreKitIds.h"
#include "MoltenCoreRework.h"
#include "MoltenCoreShared.h"
#include "MoltenCoreTestCommand.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "ScriptedCreature.h"
#include "SpawnedAdds.h"
#include "StringFormat.h"
#include <algorithm>
#include <array>
#include <limits>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

using namespace Acore::ChatCommands;

namespace
{
    using namespace McGehennas;

    using BossMechanics::MechanicHandle;
    using BossMechanics::MechanicRef;
    using BossMechanics::Role;
    using Ms = Milliseconds;

    constexpr float kWholeMap = std::numeric_limits<float>::max();

    // One Rain or one Fist, from its warning to its last tick.
    struct Fire
    {
        uint32 landMs = 0;
        bool fist = false;
        bool storm = false;                     // a Rain of the Drought
        bool looked = false;                    // the fire is on the ground
        bool shut = false;                      // registered with the cure shut
        float pct = Tune::kFirePct;             // a tick, the same for whoever flees it and whoever stands in it
        Position at;                            // a Rain's
        ObjectGuid guard;                       // a Fist's Flamewaker
        std::vector<MechanicHandle> handles;
    };

    // A hit this file owes to a player who stood in a fire for the cure, dealt at the next update (never from inside
    // the registry's own step).
    struct Cure
    {
        ObjectGuid player;
        bool fist = false;
        float pct = 0.f;
    };

    struct OwnHits
    {
        uint32 count = 0;
        uint32 atMs = 0;
    };

    struct FightState
    {
        uint32 prevMs = 0;                      // the beats up to here are done
        uint32 skipMs = 0;                      // `.dbtest`: the clock was moved forward this much
        Phase phase = Phase::Burning;
        std::vector<Fire> fires;
        std::vector<Cure> cures;
        std::map<ObjectGuid, OwnHits> own;      // Fire hits of this fight not paid yet
        std::vector<MechanicHandle> parks;
        std::array<ObjectGuid, 2> joined;       // the Flamewakers of this fight
        uint32 parkAtMs = 0;
        uint32 swapPollMs = 0;
        SwapPlan swap;
        uint32 swapAskedMs = 0;
        // the summary line
        uint32 rains = 0;
        uint32 storms = 0;
        uint32 fists = 0;
        uint32 volleys = 0;
        uint32 droughts = 0;
        uint32 cured = 0;
        uint32 burned = 0;
        uint32 swaps = 0;
    };

    struct boss_gehennas_rework : public MoltenCoreKit::McRaidBossAI
    {
        explicit boss_gehennas_rework(Creature* creature) : McRaidBossAI(creature, kSlot)
        {
            _arena.Configure(ArenaFor(kSlot), LeashOptions(kBossKeys[kSlot]));
            MoltenCoreKit::CurseSpec spec;
            spec.spell = SPELL_CURSE;
            spec.cap = Tune::kCurseCap;
            spec.perFireHit = Tune::kBurnPerOtherHit;
            spec.onBurned = [this](Player* player, uint32 burned, uint32 left) { Burned(player, burned, left); };
            _curse.Configure(std::move(spec));
        }

        static boss_gehennas_rework* Of(Creature* creature)
        {
            return creature && creature->IsAIEnabled ? dynamic_cast<boss_gehennas_rework*>(creature->AI()) : nullptr;
        }

        // ---- the frame's hooks ----

        bool BrandBusy(uint32 /*brand*/) const override
        {
            return _f.phase == Phase::Drought
                && MoltenCoreKit::InWindows(MoltenCoreKit::kBusyGehennas, DroughtMsIn(Now()));
        }

        std::vector<Creature*> FightEnemies() override
        {
            std::vector<Creature*> out = McRaidBossAI::FightEnemies();
            for (std::size_t i = 0; i < kGuardSpawns.size(); ++i)
                if (Creature* guard = Guard(i); guard && guard->IsInCombat())
                    out.push_back(guard);
            return out;
        }

        void FightAuras(std::vector<uint32>& spells) const override
        {
            spells.insert(spells.end(), { SPELL_CURSE, SPELL_DROUGHT, SPELL_FIST_STUN, SPELL_SUNDER });
        }

        // The fire on the ground is a stalker.
        bool ZoneSummon(Creature* /*summon*/) const override { return false; }

        std::string PullDetail() const override
        {
            return Acore::StringFormat("guards={}", GuardsAlive());
        }

        void OnKill(Unit* /*killer*/) override
        {
            AddLoot(BossListRef(kSlot, Heroic()));
        }

        std::string KillDetail() const override
        {
            return Acore::StringFormat("guards={}", GuardsAlive());
        }

        // Both Flamewakers stand again before the next pull.
        void OnReset() override
        {
            _arena.Reset();
            _f = FightState{};
            _idleMs = 0;
            RaiseGuards();
        }

        // A restart in the middle of a fight: he loads whole, and a Flamewaker who had died stays away.
        void UpdateIdle(uint32 diff) override
        {
            _idleMs += diff;
            if (_idleMs < kRaisePollMs || InFight() || Won())
                return;
            _idleMs = 0;
            RaiseGuards();
        }

        void OnPull(Unit* who) override
        {
            _f = FightState{};
            Mechanic::BeginEncounter(me, { .bossStateId = kSlot });
            _arena.Engage(me);
            RaiseGuards();
            Join(who);
            _curse.Clear(me);
            Describe();
            RenewParks();
        }

        void OnFightEnd(DungeonKit::Raid::FightEnd why) override
        {
            for (Fire& fire : _f.fires)
                Drop(fire);
            DropParks();
            _curse.Clear(me);
            _curse.Spec().perFireHit = Tune::kBurnPerOtherHit;
            _arena.Reset();
            LogSummary(me, kBossKeys[kSlot], Acore::StringFormat("rains={} storms={} fists={} volleys={} droughts={} "
                "cures={} burned={} swaps={} guards={}", _f.rains, _f.storms, _f.fists, _f.volleys, _f.droughts,
                _f.cured, _f.burned, _f.swaps, GuardsAlive()));
            _f = FightState{};
            if (why == DungeonKit::Raid::FightEnd::Kill)
                return;     // the raid finishes whoever still stands
            for (std::size_t i = 0; i < kGuardSpawns.size(); ++i)
                if (Creature* guard = Guard(i); guard && guard->IsInCombat() && guard->IsAIEnabled)
                    guard->AI()->EnterEvadeMode();
        }

        void OnBeat() override
        {
            if (uint32 const late = Join(me->GetVictim()))
            {
                LogCycle("late", Acore::StringFormat("joined={} guards={}", late, GuardsAlive()));
                RenewParks();
            }
            if (_f.phase == Phase::Drought)
                Wither();
        }

        void UpdateFight(uint32 diff) override
        {
            if (!_arena.Update(me, diff))
                return;
            uint32 const now = Now();
            uint32 const prev = _f.prevMs;
            _f.prevMs = now;

            PayCures();
            _curse.Update(me, diff);
            if (Phase const phase = PhaseAt(now, Heroic()); phase != _f.phase)
                Enter(phase, now);
            UpdateFires(now);

            if (Crossed(prev, now, Tune::kCurseEveryMs, Tune::kCurseEveryMs))
                CurseBeat();
            if (Crossed(prev, now, Tune::kVolleyEveryMs, Tune::kVolleyOffsetMs))
                Volley();
            if (std::optional<RainBeat> const rain = RainDue(prev, now, Heroic()))
                Rain(rain->storm);
            for (std::size_t i = 0; i < kGuardSpawns.size(); ++i)
                if (Crossed(prev, now, Tune::kFistEveryMs, Tune::kFistOffsetMs[i]))
                    Fist(i);
            if (Crossed(prev, now, Tune::kSunderEveryMs, Tune::kSunderOffsetMs))
                Sunder();

            _f.swapPollMs += diff;
            if (_f.swapPollMs >= Tune::kSwapPollMs)
            {
                _f.swapPollMs = 0;
                UpdateSwap(now);
            }
            if (now >= _f.parkAtMs)
                RenewParks();
            DoMeleeAttackIfReady();
        }

        // ---- `.dbtest mc gehennas ...` ----

        bool TestRain() { return InFight() && Rain(_f.phase == Phase::Drought); }
        bool TestFist() { return InFight() && (Fist(0) || Fist(1)); }
        bool TestVolley() { return InFight() && Volley(); }

        bool TestStacks(uint32 stacks)
        {
            if (!InFight())
                return false;
            SetStacks(std::min(stacks, Tune::kCurseCap));
            return true;
        }

        // Moves the clock to 1 s before the next `phase` (heroic).
        bool TestPhase(Phase phase)
        {
            if (!InFight() || !Heroic())
                return false;
            uint32 const now = Now();
            uint32 const to = NextPhaseMs(now + 1000, phase) - 1000;
            for (Fire& fire : _f.fires)
                Drop(fire);
            _f.fires.clear();
            _f.skipMs += to - now;
            _f.prevMs = to;
            _f.parkAtMs = to;
            _f.swapAskedMs = to;
            if (Phase const at = PhaseAt(to, true); at != _f.phase)
                Enter(at, to);
            Log("test-clock", Acore::StringFormat("from={}s to={}s", now / 1000, to / 1000));
            return true;
        }

        void PrintState(ChatHandler* handler) const
        {
            handler->PSendSysMessage("gehennas: {}", StateLine());
            handler->PSendSysMessage("gehennas: clock {}s phase {} cursed {} fires {} guards {}", Now() / 1000,
                PhaseName(_f.phase), _curse.Carriers(me), _f.fires.size(), GuardsAlive());
            handler->PSendSysMessage("gehennas: rains {} storms {} fists {} volleys {} droughts {} cures {} burned {} "
                "swaps {}", _f.rains, _f.storms, _f.fists, _f.volleys, _f.droughts, _f.cured, _f.burned, _f.swaps);
        }

    private:
        uint32 Now() const { return FightMs() + _f.skipMs; }

        // ---- the Flamewakers ----

        void RaiseGuards()
        {
            if (!me->IsInWorld() || !me->IsAlive())
                return;
            if (uint32 const asked = RaiseSpawns(me->GetMap(), kGuardSpawns, NPC_FLAMEWAKER))
                Log("raise", Acore::StringFormat("asked={}", asked));
        }

        // A Flamewaker who stands and is not in the fight yet: both at the pull, and one that had to be raised first
        // (or was still on its way home) as soon as it can. How many joined.
        uint32 Join(Unit* who)
        {
            uint32 joined = 0;
            for (std::size_t i = 0; i < kGuardSpawns.size(); ++i)
            {
                Creature* guard = Guard(i);
                if (!guard || guard->IsInEvadeMode() || _f.joined[i] == guard->GetGUID())
                    continue;
                _f.joined[i] = guard->GetGUID();
                ApplyAddHealth(guard, (Heroic() ? Tune::kGuardHealthHeroic : Tune::kGuardHealth) * Clamped());
                DungeonKit::LinkPull(guard, who);
                Mechanic::TrackUnit(me, guard);     // the bots' trade and heal ranks look at tracked units only
                ++joined;
            }
            return joined;
        }

        // Alive, or nullptr.
        Creature* Guard(std::size_t i) const
        {
            Creature* guard = FindSpawn(me->GetMap(), kGuardSpawns[i], NPC_FLAMEWAKER);
            return guard && guard->IsAlive() ? guard : nullptr;
        }

        uint32 GuardsAlive() const
        {
            return (Guard(0) ? 1 : 0) + (Guard(1) ? 1 : 0);
        }

        // ---- N1, H1: the curse ----

        std::vector<Player*> Everyone() const { return MoltenCoreKit::LivingPlayers(me, kWholeMap); }

        void CurseBeat()
        {
            if (_f.phase == Phase::Drought)
                return;     // everyone is at the cap
            _curse.AddAll(me, 1);
            LogCycle("curse", Acore::StringFormat("cursed={}", _curse.Carriers(me)));
        }

        void SetStacks(uint32 stacks)
        {
            for (Player* p : Everyone())
                DungeonKit::AddStacks(p, SPELL_CURSE, int32(stacks) - int32(DungeonKit::Stacks(p, SPELL_CURSE)), me,
                    Tune::kCurseCap);
        }

        // The Drought holds everyone at ten stacks, whoever joins late or was decursed too, and lets no heal through.
        void Wither()
        {
            for (Player* p : Everyone())
            {
                if (DungeonKit::Stacks(p, SPELL_CURSE) < Tune::kCurseCap)
                    _curse.Add(me, p, Tune::kCurseCap);
                if (!p->HasAura(SPELL_DROUGHT))
                    me->AddAura(SPELL_DROUGHT, p);
            }
        }

        void Enter(Phase phase, uint32 now)
        {
            bool const wasLocked = _f.phase == Phase::Drought;
            bool const locked = phase == Phase::Drought;
            _f.phase = phase;
            _curse.Spec().perFireHit = locked ? 0 : Tune::kBurnPerOtherHit;
            if (locked)
            {
                ++_f.droughts;
                Talk(EMOTE_DROUGHT);
                me->CastSpell(me, SPELL_CURSE_CAST, true);
                Wither();
            }
            else if (wasLocked)
            {
                Talk(EMOTE_DROUGHT_ENDS);
                SetStacks(Tune::kCurseCap);     // the rush: they all still hold ten
                for (MapReference const& ref : me->GetMap()->GetPlayers())
                    if (Player* p = ref.GetSource())
                        p->RemoveAurasDueToSpell(SPELL_DROUGHT);
            }
            if (phase == Phase::Dark)
                Talk(EMOTE_DARK);
            // A Fist raised before a Drought it lands in is shut already and keeps its circle.
            if (locked != wasLocked)
                for (Fire& fire : _f.fires)
                    if (fire.shut != ShutAtNext(fire, now))
                        Register(fire, now);
            LogCycle(PhaseName(phase), Acore::StringFormat("n={} clock={}s players={}", _f.droughts, now / 1000,
                Everyone().size()));
        }

        void NoteOwn(ObjectGuid player)
        {
            uint32 const now = Now();
            OwnHits& own = _f.own[player];
            if (now - own.atMs > Tune::kOwnHitKeepMs)
                own.count = 0;
            ++own.count;
            own.atMs = now;
        }

        // The shared curse took one stack a Fire hit; this fight's own fire takes three.
        void Burned(Player* player, uint32 burned, uint32 left)
        {
            uint32 owed = 0;
            if (auto const it = _f.own.find(player->GetGUID()); it != _f.own.end())
            {
                if (Now() - it->second.atMs <= Tune::kOwnHitKeepMs)
                    owed = std::min(OwedStacks(it->second.count, burned), left);
                _f.own.erase(it);
            }
            if (owed)
                left = DungeonKit::AddStacks(player, SPELL_CURSE, -int32(owed), me, Tune::kCurseCap);
            _f.burned += burned + owed;
            if (burned)
                player->CastSpell(player, SPELL_BURN_OFF, true);
        }

        // ---- a scripted hit ----

        // The brand of Koro Inspires whoever stands near a standard, and no percent hit reads the aura (rule 3).
        static float Grown(Unit const* dealer, float pct)
        {
            return InspiredPct(pct, dealer->HasAura(MoltenCoreKit::SPELL_BRAND_INSPIRE));
        }

        void Hit(Player* player, uint32 spell, float pct)
        {
            int32 const damage = int32(DungeonKit::RefFlatOn(me, player, pct));
            me->CastCustomSpell(player, spell, &damage, nullptr, nullptr, true);
        }

        void PayCures()
        {
            std::vector<Cure> const cures = std::move(_f.cures);
            _f.cures.clear();
            for (Cure const& cure : cures)
            {
                Player* p = ObjectAccessor::GetPlayer(*me, cure.player);
                if (!p || !p->IsAlive())
                    continue;
                ++_f.cured;
                NoteOwn(cure.player);
                Hit(p, cure.fist ? SPELL_FIST_CURE : SPELL_RAIN_CURE, cure.pct);
                if (cure.fist && p->IsAlive())
                    me->CastSpell(p, SPELL_FIST_STUN, true);
            }
        }

        // ---- N3, H4: the volley ----

        bool Volley()
        {
            uint32 const perK = VolleyPerPlayers(_f.phase);
            if (!perK)
                return false;
            std::vector<Player*> targets = RandomPlayers(me, kSlot, Targets(perK), true);
            Player* tank = me->GetVictim() ? me->GetVictim()->ToPlayer() : nullptr;
            if (tank && std::find(targets.begin(), targets.end(), tank) == targets.end())
                targets.push_back(tank);
            if (targets.empty())
                return false;
            ++_f.volleys;
            me->CastSpell(me, SPELL_VOLLEY_CAST, true);
            float const pct = Grown(me, Tune::kVolleyPct);
            for (Player* p : targets)
                Hit(p, SPELL_VOLLEY, pct);
            LogCycle("volley", Acore::StringFormat("n={} players={} phase={}", _f.volleys, targets.size(),
                PhaseName(_f.phase)));
            return true;
        }

        // ---- N2, N4, H2: the fires ----

        bool Rain(bool storm)
        {
            std::vector<Player*> const under = RandomPlayers(me, kSlot, storm ? Targets(Tune::kStormPerPlayers) : 1);
            if (under.empty())
                return false;
            uint32 const now = Now();
            for (Player* p : under)
            {
                Fire fire;
                fire.landMs = now + Tune::kRainWarnMs;
                fire.storm = storm;
                fire.pct = Grown(me, Tune::kFirePct);
                fire.at = p->GetPosition();
                Register(fire, now);
                _f.fires.push_back(std::move(fire));
            }
            uint32& count = storm ? _f.storms : _f.rains;
            ++count;
            LogCycle(storm ? "firestorm" : "rain", Acore::StringFormat("n={} circles={} first={}", count, under.size(),
                under.front()->GetName()));
            return true;
        }

        bool Fist(std::size_t i)
        {
            Creature* guard = Guard(i);
            if (!guard || !guard->IsInCombat() || guard->HasUnitState(UNIT_STATE_CASTING | UNIT_STATE_STUNNED))
                return false;
            uint32 const now = Now();
            Fire fire;
            fire.landMs = now + Tune::kFistWindupMs;
            fire.fist = true;
            fire.guard = guard->GetGUID();
            fire.pct = Grown(guard, Tune::kFirePct);
            guard->CastSpell(guard, SPELL_FIST_BAR, false);     // it stands still for its own bar
            Register(fire, now);
            _f.fires.push_back(std::move(fire));
            ++_f.fists;
            LogCycle("fist", Acore::StringFormat("n={} guard={} cure={}", _f.fists, i, _f.fires.back().shut ? 0 : 1));
            return true;
        }

        void Drop(Fire& fire)
        {
            for (MechanicHandle handle : fire.handles)
                Mechanic::Cancel(me, handle);
            fire.handles.clear();
        }

        static BossMechanics::Eligibility Cursed(uint8 minStacks, uint8 maxStacks, Role roles = Role::Any)
        {
            BossMechanics::Eligibility who;
            who.roles = roles;
            who.auraSpell = SPELL_CURSE;
            who.minStacks = minStacks;
            who.maxStacks = maxStacks;
            return who;
        }

        static std::optional<uint32> NextTick(Fire const& fire, uint32 now)
        {
            return fire.fist ? std::optional<uint32>(fire.landMs) : NextRainTick(fire.landMs, now);
        }

        bool ShutAtNext(Fire const& fire, uint32 now) const
        {
            std::optional<uint32> const next = NextTick(fire, now);
            return next && CureShut(*next, Heroic());
        }

        // `fire` as the cure will stand at its next tick (open, or shut by a Drought), from that tick on.
        void Register(Fire& fire, uint32 now)
        {
            Drop(fire);
            Creature* guard = fire.fist ? ObjectAccessor::GetCreature(*me, fire.guard) : nullptr;
            if (fire.fist && (!guard || !guard->IsAlive() || now >= fire.landMs))
                return;
            std::optional<uint32> const next = NextTick(fire, now);
            if (!next)
                return;
            fire.shut = CureShut(*next, Heroic());
            BossMechanics::Anchor const at = guard ? BossMechanics::Anchor(guard) : BossMechanics::Anchor(fire.at);
            float const radius = fire.fist ? Tune::kFistRadiusYd : Tune::kRainRadiusYd;
            Ms const warn(*next - now);
            Ms const burn(fire.landMs + Tune::kRainBurnMs - std::min(*next, fire.landMs + Tune::kRainBurnMs));

            auto zone = [&](BossMechanics::Eligibility const& who, bool shown)
            {
                MechanicRef ref = Mechanic::Circle(me, at, radius, warn);
                ref.Damage(fire.pct).TankDamage(fire.pct).School(SPELL_SCHOOL_FIRE)
                    .Spell(fire.fist ? SPELL_FIST : SPELL_RAIN).Eligible(who).Within(FloorBounds(kSlot))
                    .Tag(fire.fist ? TAG_FIST : fire.shut ? TAG_FIRESTORM : TAG_RAIN)
                    .OnHit([this](Unit* hit)
                    {
                        if (hit && hit->IsPlayer())
                            NoteOwn(hit->GetGUID());
                    });
                if (fire.fist)
                    ref.Rider(SPELL_FIST_STUN);
                else
                    ref.Persistent(burn, Ms(Tune::kRainTickMs));
                if (!shown)
                    ref.NoTelegraph();
                fire.handles.push_back(ref.Handle());
            };

            if (fire.shut)
            {
                zone(BossMechanics::Eligibility{}, true);
                return;
            }
            zone(Cursed(0, Tune::kCureAtStacks - 1), true);
            // A Fist cures whoever fights beside it; healers and casters stay out of the stun at any count.
            if (fire.fist)
                zone(Cursed(Tune::kCureAtStacks, 255, Role::Healer | Role::Ranged), false);

            BossMechanics::Ordering order;
            order.mostHealthBandPct = Tune::kCureHealthBandPct;
            bool const fist = fire.fist;
            float const pct = fire.pct;
            MechanicRef soak = Mechanic::Soak(me, at, radius,
                uint8(std::min<uint32>(Targets(Tune::kCurePerPlayers), 40)), warn);
            soak.Eligible(Cursed(Tune::kCureAtStacks, 255, fist ? Role::Melee | Role::Tank : Role::Any)).Order(order)
                .OneClaimPerBot().MissedSoak(BossMechanics::MissedSoakMode::Never).Within(FloorBounds(kSlot))
                .NoTelegraph().Tag(TAG_CURE).OnResolve([this, fist, pct](BossMechanics::ResolveResult const& r)
                {
                    for (ObjectGuid const& guid : r.hits)
                        _f.cures.push_back({ guid, fist, pct });
                });
            if (fist)
                soak.HealerWithinTankReach();
            else
                soak.HealerWithinTankReach().Persistent(burn, Ms(Tune::kRainTickMs));
            fire.handles.push_back(soak.Handle());
        }

        void UpdateFires(uint32 now)
        {
            for (auto it = _f.fires.begin(); it != _f.fires.end();)
            {
                Fire& fire = *it;
                bool over = now >= fire.landMs + (fire.fist ? 1000 : Tune::kRainBurnMs);
                if (fire.fist && now < fire.landMs)
                {
                    Creature* guard = ObjectAccessor::GetCreature(*me, fire.guard);
                    over = !guard || !guard->IsAlive();     // put down in its windup: no Fist
                }
                if (over)
                {
                    Drop(fire);
                    it = _f.fires.erase(it);
                    continue;
                }
                if (!fire.fist && !fire.looked && now >= fire.landMs)
                {
                    fire.looked = true;
                    if (Creature* look = me->SummonCreature(MoltenCoreKit::NPC_KIT_STALKER, fire.at,
                        TEMPSUMMON_TIMED_DESPAWN, Tune::kRainBurnMs))
                    {
                        look->SetReactState(REACT_PASSIVE);
                        look->CastSpell(look, SPELL_RAIN_LOOK, true);
                    }
                }
                ++it;
            }
        }

        // ---- N5: the tanks ----

        // One clock for both Flamewakers: a tank who holds the two gains one stack a beat, not two. The giver's five
        // then run out about when the taker has his, or a beat or two later when his taunt came late.
        void Sunder()
        {
            std::vector<Player*> held;
            for (std::size_t i = 0; i < kGuardSpawns.size(); ++i)
            {
                Creature* guard = Guard(i);
                Player* tank = guard && guard->GetVictim() ? guard->GetVictim()->ToPlayer() : nullptr;
                if (!tank || !tank->IsAlive() || guard->GetExactDist2d(tank) > Tune::kSunderReachYd
                    || std::find(held.begin(), held.end(), tank) != held.end())
                    continue;
                held.push_back(tank);
                uint32 const stacks = DungeonKit::AddStacks(tank, SPELL_SUNDER, 1, me, Tune::kSunderMax);
                LogCycle("sunder", Acore::StringFormat("tank={} stacks={}", tank->GetName(), stacks));
            }
        }

        void UpdateSwap(uint32 now)
        {
            TankView view;
            auto tankOf = [](Creature const* unit) -> Player*
            {
                return unit && unit->GetVictim() ? unit->GetVictim()->ToPlayer() : nullptr;
            };
            if (Player const* tank = tankOf(me))
            {
                view.bossTank = tank->GetGUID().GetRawValue();
                view.bossTankStacks = DungeonKit::Stacks(tank, SPELL_SUNDER);
            }
            for (std::size_t i = 0; i < kGuardSpawns.size(); ++i)
                if (Player const* tank = tankOf(Guard(i)))
                {
                    view.guardTank[i] = tank->GetGUID().GetRawValue();
                    view.guardTankStacks[i] = DungeonKit::Stacks(tank, SPELL_SUNDER);
                }
            for (Player const* p : Everyone())
                if (p->GetGUID().GetRawValue() != view.bossTank)
                    view.otherStacks = std::max(view.otherStacks, DungeonKit::Stacks(p, SPELL_SUNDER));

            SwapPlan const plan = DecideSwap(view);
            bool const fresh = !(plan == _f.swap);
            _f.swap = plan;
            if (plan.what == Swap::None || (!fresh && now < _f.swapAskedMs + Tune::kSwapWithinMs))
                return;
            _f.swapAskedMs = now;
            if (plan.what == Swap::Boss)
                Mechanic::TauntSwapNow(me, nullptr, Ms(Tune::kSwapWithinMs));
            else
                for (std::size_t i = 0; i < kGuardSpawns.size(); ++i)
                    if (Creature* guard = plan.guards & (1u << i) ? Guard(i) : nullptr)
                        Mechanic::TauntSwapNow(me, guard, Ms(Tune::kSwapWithinMs));
            if (!fresh)
                return;
            ++_f.swaps;
            LogCycle("swap", Acore::StringFormat("n={} take={} guards={} boss_stacks={} other_stacks={}", _f.swaps,
                plan.what == Swap::Boss ? "gehennas" : "guards", plan.guards, view.bossTankStacks, view.otherStacks));
        }

        void DropParks()
        {
            for (MechanicHandle handle : _f.parks)
                Mechanic::Cancel(me, handle);
            _f.parks.clear();
        }

        // Bots only: whoever holds a Flamewaker keeps it east of him. The tank role keeps the spot from being ground
        // that the others leave.
        void RenewParks()
        {
            DropParks();
            Position const spot(kGuardSpot.x, kGuardSpot.y, kGuardSpotZ, 0.f);
            BossMechanics::Eligibility tanks;
            tanks.roles = BossMechanics::Role::Tank;
            for (std::size_t i = 0; i < kGuardSpawns.size(); ++i)
                if (Creature* guard = Guard(i))
                {
                    MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(spot), Tune::kParkRadiusYd,
                        Ms(Tune::kParkMs));
                    ref.Park(guard).NoTelegraph().Eligible(tanks).Within(FloorBounds(kSlot)).Tag(TAG_GUARD_PARK);
                    _f.parks.push_back(ref.Handle());
                }
            _f.parkAtMs = Now() + Tune::kParkRenewMs;
        }

        void Describe()
        {
            BossMechanics::Descriptor d;
            // Him only: the Flamewakers are the melee's cure and are left alive.
            d.targets.emplace_back(uint32(NPC_GEHENNAS), int8(5), BossMechanics::Who::Dps);
            d.targets.emplace_back(uint32(NPC_FLAMEWAKER), int8(2), BossMechanics::Who::AssistTank);
            d.ignores.push_back(BossMechanics::IgnoreEntry(NPC_FLAMEWAKER).For(BossMechanics::Who::Dps));
            // Events only (UpdateSwap): a count alone would strand the trade after its first taunt.
            d.tauntSwaps.emplace_back(uint32(NPC_GEHENNAS), uint32(SPELL_SUNDER), uint8(0));
            d.tauntSwaps.emplace_back(uint32(NPC_FLAMEWAKER), uint32(SPELL_SUNDER), uint8(0));
            // Whoever holds him or a Flamewaker keeps full priority at any stack (tankWeight 0); everyone else ranks by
            // what a heal is worth.
            d.healWeights.emplace_back(uint32(SPELL_CURSE), float(Tune::kCurseHealingPct));
            Mechanic::Describe(me, std::move(d));
        }

        FightState _f;
        MoltenCoreKit::HealingCurse _curse;
        DungeonKit::ArenaGuard _arena;
        uint32 _idleMs = 0;
    };

    // ---- the Flamewakers (11661; both spawns are his) ----

    struct npc_mcore_flamewaker : public ScriptedAI
    {
        explicit npc_mcore_flamewaker(Creature* creature) : ScriptedAI(creature) { }

        void Reset() override
        {
            _strikeMs = urand(Tune::kStrikeMinMs, Tune::kStrikeMaxMs);
        }

        // Whoever is pulled first pulls the others: he pulls the second Flamewaker.
        void JustEngagedWith(Unit* who) override
        {
            ScriptedAI::JustEngagedWith(who);
            if (boss_gehennas_rework* boss = Boss())
                DungeonKit::LinkPull(boss->me, who);
        }

        // It never leaves a fight he is still in.
        void EnterEvadeMode(EvadeReason why) override
        {
            boss_gehennas_rework* boss = Boss();
            Unit* next = boss && boss->InFight() && me->IsAlive() ? boss->me->GetVictim() : nullptr;
            if (!next)
            {
                ScriptedAI::EnterEvadeMode(why);
                return;
            }
            me->EngageWithTarget(next);
            AttackStart(next);
        }

        void UpdateAI(uint32 diff) override
        {
            NoAssist(me);
            if (!UpdateVictim() || me->HasUnitState(UNIT_STATE_CASTING))
                return;
            if (_strikeMs > diff)
                _strikeMs -= diff;
            else if (me->IsWithinMeleeRange(me->GetVictim()))
            {
                DoCastVictim(kStockStrike);
                _strikeMs = urand(Tune::kStrikeMinMs, Tune::kStrikeMaxMs);
            }
            DoMeleeAttackIfReady();
        }

    private:
        boss_gehennas_rework* Boss() const
        {
            for (BossSpawn const& spawn : kBossSpawns)
            {
                if (spawn.slot != kSlot)
                    continue;
                auto const range = me->GetMap()->GetCreatureBySpawnIdStore().equal_range(spawn.guid);
                for (auto it = range.first; it != range.second; ++it)
                    if (it->second && it->second->IsAlive())
                        if (boss_gehennas_rework* ai = boss_gehennas_rework::Of(it->second))
                            return ai;
            }
            return nullptr;
        }

        uint32 _strikeMs = Tune::kStrikeMinMs;
    };

    // ---- `.dbtest mc gehennas <subcommand>` ----

    boss_gehennas_rework* FindAI(ChatHandler* handler)
    {
        Creature* boss = McTest::FindBoss(handler, NPC_GEHENNAS);
        boss_gehennas_rework* ai = boss_gehennas_rework::Of(boss);
        if (boss && !ai)
            handler->SendErrorMessage("gehennas: not on boss_gehennas_rework");
        return ai;
    }

    bool Say(ChatHandler* handler, char const* what, bool fired)
    {
        if (fired)
            handler->PSendSysMessage("gehennas {}: done", what);
        else
            handler->SendErrorMessage("gehennas {}: refused (no fight, the wrong difficulty or phase, or no target)",
                what);
        return fired;
    }

    bool HandleRain(ChatHandler* handler)
    {
        boss_gehennas_rework* ai = FindAI(handler);
        return ai && Say(handler, "rain", ai->TestRain());
    }

    bool HandleFist(ChatHandler* handler)
    {
        boss_gehennas_rework* ai = FindAI(handler);
        return ai && Say(handler, "fist", ai->TestFist());
    }

    bool HandleVolley(ChatHandler* handler)
    {
        boss_gehennas_rework* ai = FindAI(handler);
        return ai && Say(handler, "volley", ai->TestVolley());
    }

    bool HandleStacks(ChatHandler* handler, uint32 stacks)
    {
        boss_gehennas_rework* ai = FindAI(handler);
        return ai && Say(handler, "stacks", ai->TestStacks(stacks));
    }

    bool HandleDrought(ChatHandler* handler)
    {
        boss_gehennas_rework* ai = FindAI(handler);
        return ai && Say(handler, "drought", ai->TestPhase(Phase::Drought));
    }

    bool HandleDark(ChatHandler* handler)
    {
        boss_gehennas_rework* ai = FindAI(handler);
        return ai && Say(handler, "dark", ai->TestPhase(Phase::Dark));
    }

    bool HandleState(ChatHandler* handler)
    {
        boss_gehennas_rework* ai = FindAI(handler);
        if (!ai)
            return false;
        ai->PrintState(handler);
        return true;
    }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "", McTest::BossRun<kSlot>, SEC_GAMEMASTER, Console::No },
            { "info", McTest::BossInfo<kSlot>, SEC_GAMEMASTER, Console::No },
            { "state", HandleState, SEC_GAMEMASTER, Console::No },
            { "rain", HandleRain, SEC_GAMEMASTER, Console::No },
            { "fist", HandleFist, SEC_GAMEMASTER, Console::No },
            { "volley", HandleVolley, SEC_GAMEMASTER, Console::No },
            { "stacks", HandleStacks, SEC_GAMEMASTER, Console::No },
            { "drought", HandleDrought, SEC_GAMEMASTER, Console::No },
            { "dark", HandleDark, SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_gehennas_rework()
{
    RegisterDungeonReworkCreatureAI(boss_gehennas_rework, kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_mcore_flamewaker, kInstanceScriptName);
    MoltenCoreKit::RegisterBurnableCurse(SPELL_CURSE);
    McTest::RegisterBoss(kBossKeys[kSlot], TestCommands());
}
