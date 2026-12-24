/*
 * mod-dungeon-bosses, Molten Core D4: Garr (12057) and his eight Firesworn (12099)
 * (docs/dungeons/molten-core-garr-rework.md; HANDOFF 3.2, 3.6, 3.7, 3.12, section 10 #23 A, #25 A, #28 A; numbers and
 * rules in GarrLogic.h). McRaidBossAI (MoltenCoreKit.h) does the health per player, the pull, evade and kill lines, the
 * reset, the carried brands and the embers.
 *
 *   boss_garr_rework           every 45 s he calls one Firesworn. It marches on him, channels when it reaches him (or
 *                              30 s after the call at the latest) and bursts over the raid; put down first, it kneels
 *                              and its Eruption cracks him when he is near. Shackles, the Pulse, Frenzy, Reforged and
 *                              every registry mechanic are his.
 *   npc_garr_firesworn_rework  one of the eight: melee only. Its DamageTaken holds it at 1 health and tells him; the
 *                              kneel and the burst come from his next update.
 *
 * The march is FixatedRunner's (MoltenCoreKit.h), not FireswornMarch: that one takes no damage once it has touched its
 * goal, has one radius for both bursts and no fuse; his can still be killed in the channel, bursts over 45 or 15 yd
 * and goes off after 30 s wherever it is.
 *
 * The bots (section 10 #28 A, the kite's plan A): a Flee circle on the called one, for his own tank alone, toward a
 * marker in the pack's middle. KiteWalks says when. Between two calls a Park brings him back to 25 yd from the pack,
 * and another holds the pack 12 yd east of his spawn. The lines "garr trace" and "garr kite" are the drill's
 * (molten-core-kite-a, DrillMoltenCore.cpp), once a second of a call and once at its end: they judge the walk's lead on
 * the real fight.
 *
 * Every firing logs one line "mc garr <mechanic> ..."; the end logs the counters.
 * `.dbtest mc garr info|state|call|touch|down|reforge|shackles|pulse|crack <n>|frenzy <n>`.
 *
 * Mirrored stock code (AGENTS.md credit rule): Separation Anxiety cast on himself at the pull and the stock emote at a
 * call come from src/server/scripts/EasternKingdoms/BlackrockMountain/MoltenCore/boss_garr.cpp (untouched; authors from
 * its git history: Andrius Peleckas, T1ti, Kitzunu, Nefertumm, Maelthyr, Winfidonarleyan, Kargatum, Francesco Borzi,
 * Jelle Meeus, IntelligentQuantum, Yehonal, Andrew, sogladev, Grimdhex, 天鹭).
 */

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "BrandsLogic.h"
#include "Chat.h"
#include "ChatCommand.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitFields.h"
#include "DungeonKitLink.h"
#include "DungeonKitRingLogic.h"
#include "GarrLogic.h"
#include "InstanceScript.h"
#include "Map.h"
#include "MechanicBotGuard.h"
#include "MechanicBotView.h"
#include "MechanicDescriptor.h"
#include "MoltenCoreDrill.h"
#include "MoltenCoreKit.h"
#include "MoltenCoreKitIds.h"
#include "MoltenCoreRework.h"
#include "MoltenCoreShared.h"
#include "MoltenCoreTestCommand.h"
#include "MoveSpline.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "Random.h"
#include "ScriptedCreature.h"
#include "SharedDefines.h"
#include "SpawnedAdds.h"
#include "SpellAuras.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include "Unit.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>
#include <optional>
#include <string>
#include <vector>

#if BOSS_MECHANICS_WITH_BOTS
#include "MechanicBotBrain.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#endif

using namespace Acore::ChatCommands;

namespace
{
    using namespace McGarr;
    using BossMechanics::MechanicHandle;
    using BossMechanics::MechanicRef;

    static_assert(uint32(TAG_KITE) == uint32(BossMechanics::Drill::MoltenCore::TAG_KITE_FLEE)
        && uint32(TAG_ERUPTION) == uint32(BossMechanics::Drill::MoltenCore::TAG_KITE_BURST));

    char constexpr kKey[] = "garr";
    float constexpr kZoneYd = 150.f;
    float constexpr kEruptionZYd = 8.f;             // his floor falls and rises inside a 15 yd circle
    uint32 constexpr kReforgedCorpseMs = 10000;

    Milliseconds Ms(uint32 ms)
    {
        return Milliseconds(ms);
    }

    struct boss_garr_rework : public MoltenCoreKit::McRaidBossAI
    {
        explicit boss_garr_rework(Creature* creature) : McRaidBossAI(creature, kSlot),
            _room(ArenaFor(kSlot)), _arena(ArenaFor(kSlot), LeashOptions(kKey)) { }

        // ---- the Firesworn's side ----

        // The eight never leave the fight, and none dies before its Eruption.
        bool HoldsPack() const { return _holds; }

        // Called or kneeling: it does not fight.
        bool Spoken(ObjectGuid unit) const
        {
            return _holds && ((_clock.Active() && _called == unit) || IsKneeling(unit));
        }

        bool IsKneeling(ObjectGuid unit) const
        {
            return std::any_of(_f.kneeling.begin(), _f.kneeling.end(), [unit](Kneeler const& k)
            {
                return k.unit == unit;
            });
        }

        // From a Firesworn's DamageTaken: noted only (rule 11), handled in his next update.
        void FireswornDown(ObjectGuid unit) { _f.down.push_back(unit); }

        // ---- `.dbtest mc garr` ----

        bool TestFight() const { return InFight() && _holds; }
        void TestCall() { Call(); }
        void TestReforge() { Reforge("test"); }
        void TestShackles() { Shackles(); }
        void TestPulse() { Pulse(); }

        void TestTouch()
        {
            if (Creature* unit = Called(); unit && _clock.Touch())
                Channel(unit, "test");
        }

        void TestDown()
        {
            if (Creature* unit = Called())
                _f.down.push_back(unit->GetGUID());
        }

        void TestCrack(uint32 stacks)
        {
            Uncrack();
            for (uint32 i = 0; i < stacks; ++i)
                Crack();
        }

        void TestFrenzy(uint32 stacks)
        {
            me->RemoveAurasDueToSpell(SPELL_FRENZY);
            for (uint32 i = 0; i < stacks; ++i)
                AddFrenzy();
        }

        std::string TestState() const
        {
            static constexpr char const* kSteps[] = { "none", "march", "channel", "kneel" };
            Creature* unit = Called();
            return Acore::StringFormat("t={} calls={} step={} age={:.1f} gap={:.1f} sworn={} kneeling={} frenzy={} "
                "cracked={} walk={} pack={:.1f}", FightMs() / 1000, _f.calls, kSteps[std::size_t(_clock.Step())],
                _clock.AgeMs() / 1000.f, unit ? unit->GetExactDist2d(me) : 0.f, uint32(Uncalled().size()),
                uint32(_f.kneeling.size()), Frenzy(), Cracks(), _k.walking ? 1 : 0, me->GetExactDist2d(&_pack));
        }

        // ---- the frame's hooks ----

        // All eight stand again before the next pull.
        void OnReset() override
        {
            Forget();
            _arena.Reset();
            _idleMs = 0;
            RaiseSworn();
        }

        // A restart in the middle of a fight: he loads whole, and those who had died stay away.
        void UpdateIdle(uint32 diff) override
        {
            _idleMs += diff;
            if (_idleMs < kRaisePollMs || InFight() || Won())
                return;

            _idleMs = 0;
            RaiseSworn();
        }

        void OnPull(Unit* who) override
        {
            Forget();
            _holds = true;

            BossMechanics::EncounterOptions options;
            options.bossStateId = kSlot;
            Mechanic::BeginEncounter(me, options);

            RaiseSworn();
            Join(who);

            // Stock: whoever strays past 40 yd from him hits four times as hard.
            DoCastSelf(SPELL_SEPARATION_ANXIETY, true);

            _pack = Ground({ Tune::kPackX, Tune::kPackY });
            if (Creature* marker = me->SummonCreature(MoltenCoreKit::NPC_KIT_STALKER, _pack,
                TEMPSUMMON_MANUAL_DESPAWN))
            {
                marker->SetReactState(REACT_PASSIVE);
                _marker = marker->GetGUID();
            }

            _arena.Engage(me);
            RenewHolds();
            Describe();
        }

        void OnFightEnd(DungeonKit::Raid::FightEnd why) override
        {
            _holds = false;
            StopWalk();
            _runner.Stop(me);
            _clock.Stop();
            DropBeam();
            DropHolds();
            for (Kneeler const& k : _f.kneeling)
                Mechanic::Cancel(me, k.circle);

            LogSummary(me, kKey, Counters());
            for (uint32 spell : { SPELL_FRENZY, SPELL_CRACKED, SPELL_CRACKED_HEROIC })
                me->RemoveAurasDueToSpell(spell);

            std::vector<ObjectGuid> const sworn = _sworn;
            for (ObjectGuid guid : sworn)
                if (Creature* unit = ObjectAccessor::GetCreature(*me, guid); unit && unit->IsAlive())
                {
                    Release(unit);
                    if (why == DungeonKit::Raid::FightEnd::Kill)
                        unit->KillSelf();       // they are pieces of him: no Eruption, and they stay down with him
                    else if (unit->IsInCombat() && unit->IsAIEnabled)
                        unit->AI()->EnterEvadeMode(EVADE_REASON_OTHER);
                }

            _arena.Reset();
            Forget();
        }

        void OnKill(Unit* /*killer*/) override
        {
            AddLoot(BossListRef(kSlot, Heroic()));
        }

        std::string KillDetail() const override { return Counters(); }

        bool ZoneSummon(Creature* summon) const override
        {
            return summon && summon->GetEntry() == NPC_FIRESWORN;
        }

        void FightAuras(std::vector<uint32>& spells) const override
        {
            spells.insert(spells.end(), { SPELL_SHACKLES, SPELL_SHACKLES_URGENT });
        }

        // ---- the brands ----

        bool BrandBusy(uint32 /*brand*/) const override
        {
            Creature* unit = Called();
            return unit && BusyWithCall(_clock.Step(), unit->GetExactDist2d(me));
        }

        std::vector<Creature*> FightEnemies() override
        {
            std::vector<Creature*> out{ me };
            for (Creature* unit : Living())
                if (!IsKneeling(unit->GetGUID()))
                    out.push_back(unit);

            return out;
        }

        // Shackled: a bomb or a mark on them could not be walked out.
        std::vector<uint32> MarkAuras() const override { return { SPELL_SHACKLES, SPELL_SHACKLES_URGENT }; }

        // ---- the fight ----

        void OnBeat() override
        {
            if (uint32 const late = Join(me->GetVictim()))
            {
                DoCastSelf(SPELL_SEPARATION_ANXIETY, true);     // the fence, for them too
                DropPackHold();
                Fire("late", Acore::StringFormat("joined={} sworn={}", late, uint32(Living().size())));
                Describe();
            }

            FollowPack();
            if (_f.packHold && FightMs() - _f.packHoldAt >= Tune::kHoldRenewMs)
                DropPackHold();

            // He stands well again, or a call is out.
            if (_f.bossHold && (FightMs() - _f.bossHoldAt >= Tune::kHoldRenewMs || !RestSpot()))
                DropBossHold();

            RenewHolds();
            Urge();
        }

        void UpdateFight(uint32 diff) override
        {
            if (!_arena.Update(me, diff))
                return;     // evading

            uint32 const before = _f.ms;
            _f.ms = FightMs();

            std::vector<ObjectGuid> down;
            down.swap(_f.down);
            for (ObjectGuid guid : down)
                if (Creature* unit = ObjectAccessor::GetCreature(*me, guid); unit && unit->IsAlive())
                    Kneel(unit);

            BurstKneelers(diff);
            UpdateCall(diff);

            if (CallsBy(_f.ms) != CallsBy(before))
                Call();

            if (Beat(before, _f.ms, Tune::kPulseEveryMs))
                Pulse();

            if (Beat(before, _f.ms, Tune::kShacklesEveryMs))
                Shackles();

            DoMeleeAttackIfReady();
        }

    private:
        // A Firesworn at zero health: 3 s on its knees, then its Eruption.
        struct Kneeler
        {
            ObjectGuid unit;
            bool called = false;
            bool landed = false;                // the circle resolved: `hits` are its players
            uint32 ms = 0;
            MechanicHandle circle;
            std::vector<ObjectGuid> hits;
        };

        struct Fight
        {
            std::vector<ObjectGuid> down;
            std::vector<Kneeler> kneeling;
            MechanicHandle packHold;
            MechanicHandle bossHold;
            uint32 packHoldAt = 0;              // each ends by itself kHoldMs after this
            uint32 bossHoldAt = 0;
            uint32 ms = 0;                      // the beats up to here are done
            // counters
            uint32 calls = 0;
            uint32 cracks = 0;
            uint32 missed = 0;                  // a called one put down too far from him
            uint32 eruptions = 0;
            uint32 caught = 0;                  // players an Eruption hit, his tank aside
            uint32 massives = 0;
            uint32 sealed = 0;
            uint32 touched = 0;
            uint32 reforged = 0;
            uint32 shackles = 0;
            uint32 pulses = 0;
            uint32 fences = 0;
            uint32 maxCracks = 0;
        };

        // The walk of one call (the drill's `kite` row 2).
        struct Kite
        {
            MechanicHandle hint;                // the Flee circle on the called one
            ObjectGuid told;                    // whom it is for
            uint32 tickMs = 0;
            uint32 tracedAt = 0;
            uint32 walkMs = 0;
            float nearest = 1000.f;
            float packNearest = 1000.f;
            float packFarthest = 0.f;
            bool walking = false;
            bool fence = false;
            bool open = false;                  // no end line yet
        };

        void Forget()
        {
            _f = Fight();
            _k = Kite();
            _clock.Stop();
            _called.Clear();
            _sworn.clear();
            _marker.Clear();
        }

        void Fire(char const* mechanic, std::string const& detail = {}) const
        {
            LogFiring(me, kKey, mechanic, FightMs(), detail);
        }

        std::string Counters() const
        {
            return Acore::StringFormat("calls={} cracks={} missed={} massives={} touched={} sealed={} eruptions={} "
                "caught={} reforged={} shackles={} pulses={} fences={} frenzy={} maxcracks={}", _f.calls, _f.cracks,
                _f.missed, _f.massives, _f.touched, _f.sealed, _f.eruptions, _f.caught, _f.reforged, _f.shackles,
                _f.pulses, _f.fences, Frenzy(), _f.maxCracks);
        }

        // The brand of Koro Inspires him near a standard, and a percent hit does not read the aura (rule 3).
        float Scaled(float pct) const
        {
            return me->HasAura(MoltenCoreKit::SPELL_BRAND_INSPIRE) ? pct * (1.f + Tune::kInspiredPct / 100.f) : pct;
        }

        static Vec2 Flat(WorldObject const* o)
        {
            return { o->GetPositionX(), o->GetPositionY() };
        }

        Position Ground(Vec2 at) const
        {
            // His room climbs by up to 10 yd, and the map's height is searched downward from the one it is given.
            constexpr float kUpYd = 8.f;
            float const z = me->GetMapHeight(at.x, at.y, me->GetPositionZ() + kUpYd);
            return Position(at.x, at.y, z > INVALID_HEIGHT ? z : me->GetPositionZ(), 0.f);
        }

        // Everyone in the fight: leaving the room's edge does not save them.
        std::vector<Player*> Raid(WorldObject const* from, float yd) const
        {
            std::vector<Player*> out = MoltenCoreKit::LivingPlayers(from, yd);
            std::erase_if(out, [this](Player const* p) { return OutOfPlay(p) && !me->IsInCombatWith(p); });
            return out;
        }

        void Hit(GuidSet const& players, float pct, uint8 school, uint32 spell, uint32 tag)
        {
            if (players.empty())
                return;

            DungeonKit::RegistryHitSpec hit;
            hit.pct = Scaled(pct);
            hit.tankPct = hit.pct;
            hit.school = school;
            hit.spellId = spell;
            hit.weakened = false;
            hit.tag = tag;
            DungeonKit::RegistryHit(me, players, hit);
        }

        // ---- the Firesworn ----

        void RaiseSworn()
        {
            if (!me->IsInWorld() || !me->IsAlive())
                return;

            if (uint32 const asked = RaiseSpawns(me->GetMap(), kFireswornSpawns, NPC_FIRESWORN))
                Fire("raise", Acore::StringFormat("asked={}", asked));
        }

        // Every spawn of his that stands and is not in the fight yet: all eight at the pull, and one that had to be
        // raised first, or was still on its way home, as soon as it can. How many joined.
        uint32 Join(Unit* who)
        {
            uint32 joined = 0;
            for (uint32 spawn : kFireswornSpawns)
            {
                Creature* unit = FindSpawn(me->GetMap(), spawn, NPC_FIRESWORN);
                if (!unit || !unit->IsAlive() || unit->IsInEvadeMode()
                    || std::find(_sworn.begin(), _sworn.end(), unit->GetGUID()) != _sworn.end())
                    continue;

                Enlist(unit);
                DungeonKit::LinkPull(unit, who);
                ++joined;
            }
            return joined;
        }

        void Enlist(Creature* unit)
        {
            _sworn.push_back(unit->GetGUID());
            Mechanic::TrackUnit(me, unit);
            ApplyAddHealth(unit, FireswornHealth(Heroic(), Clamped()));
        }

        std::vector<Creature*> Living() const
        {
            std::vector<Creature*> out;
            for (ObjectGuid guid : _sworn)
                if (Creature* unit = ObjectAccessor::GetCreature(*me, guid); unit && unit->IsAlive())
                    out.push_back(unit);

            return out;
        }

        // The pack: standing, not called.
        std::vector<Creature*> Uncalled() const
        {
            std::vector<Creature*> out = Living();
            std::erase_if(out, [this](Creature const* unit) { return Spoken(unit->GetGUID()); });
            return out;
        }

        // The called one, living.
        Creature* Called() const
        {
            Creature* unit = _clock.Active() ? ObjectAccessor::GetCreature(*me, _called) : nullptr;
            return unit && unit->IsAlive() ? unit : nullptr;
        }

        static void Still(Creature* unit)
        {
            unit->SetReactState(REACT_PASSIVE);
            unit->AttackStop();
            unit->StopMoving();
            unit->GetMotionMaster()->Clear();
            unit->SetControlled(true, UNIT_STATE_ROOT);
        }

        static void Release(Creature* unit)
        {
            for (uint32 spell : { uint32(SPELL_CALLED), uint32(SPELL_QUICKENING),
                uint32(MoltenCoreKit::SPELL_FIRESWORN_CHANNEL), uint32(MoltenCoreKit::SPELL_FIRESWORN_KNEEL) })
                unit->RemoveAurasDueToSpell(spell);

            unit->SetControlled(false, UNIT_STATE_ROOT);
            unit->RemoveUnitFlag(UNIT_FLAG_NON_ATTACKABLE);
            unit->SetReactState(REACT_AGGRESSIVE);
        }

        // ---- N1: the Call ----

        void Call()
        {
            if (_clock.Active())
            {
                Fire("call-skipped", "why=one-is-out");
                return;
            }

            std::vector<Creature*> pack = Uncalled();
            if (pack.empty() && Heroic())
            {
                Reforge("none-left");
                pack = Uncalled();
            }

            if (pack.empty())
            {
                Fire("call-skipped", "why=none-left");
                return;
            }

            Creature* unit = pack[urand(0, uint32(pack.size()) - 1)];
            ++_f.calls;
            _called = unit->GetGUID();
            _clock.Start();
            _k = Kite();
            _k.open = true;
            Talk(EMOTE_CALL, me);

            // No banish holds it: the aura takes one off and keeps the next away.
            unit->RemoveAurasWithMechanic(1u << MECHANIC_BANISH);
            unit->CastSpell(unit, SPELL_CALLED, true);
            unit->SetReactState(REACT_PASSIVE);
            unit->AttackStop();

            uint32 const frenzy = Frenzy();
            if (Heroic() && frenzy)
                unit->CastSpell(unit, SPELL_QUICKENING, true);

            MoltenCoreKit::RunnerSpec spec;
            spec.chase.speed = MarchSpeed(Heroic(), frenzy);
            spec.chase.honorSlows = false;
            spec.chase.reach = Tune::kTouchYd;
            spec.chase.endOnArrive = true;
            spec.chase.fixate = false;          // it marches and never swings
            spec.fleeYd = 0.f;                  // his tank's walk is this file's (UpdateKite)
            spec.onArrive = [this](Creature* /*unit*/, Unit* /*him*/) { _clock.Touch(); };
            bool const off = _runner.Start(me, unit, me, std::move(spec));
            ShowBeam(unit);
            DropBossHold();
            Fire("call", Acore::StringFormat("n={} guid={} speed={:.2f} gap={:.1f} health={} left={} frenzy={}{}",
                _f.calls, unit->GetGUID().GetCounter(), MarchSpeed(Heroic(), frenzy), unit->GetExactDist2d(me),
                unit->GetHealth(), uint32(pack.size()) - 1, frenzy, off ? "" : " REFUSED"));

            // H4: the last of the pack is on its way.
            if (Heroic() && pack.size() == 1)
                Reforge("last-called");

            Describe();
        }

        void UpdateCall(uint32 diff)
        {
            if (!_clock.Active() || _clock.Step() == CallStep::Kneel)
                return;

            Creature* unit = Called();
            if (!unit)
            {
                // Gone without a kneel (a GM's kill): no Eruption, and the next call comes on its time.
                EndKite("lost", 0.f);
                _runner.Stop(me);
                _clock.Stop();
                DropBeam();
                Fire("call-lost");
                Describe();
                return;
            }

            bool const marching = _clock.Step() == CallStep::March;
            if (marching)
            {
                _runner.Update(me, diff);
                if (_clock.Step() == CallStep::Channel)
                {
                    ++_f.touched;
                    Channel(unit, "touch");
                    return;
                }
            }

            switch (_clock.Update(diff))
            {
                case CallClock::Event::Fuse:
                    Channel(unit, "fuse");
                    return;
                case CallClock::Event::Massive:
                    Massive(unit);
                    return;
                case CallClock::Event::None:
                    break;
            }

            if (marching)
                UpdateKite(unit, diff);
        }

        // ---- N2, N3: Self Destruct, Massive Eruption ----

        // Rooted, and still killable: put down now, it is an ordinary Eruption.
        void Channel(Creature* unit, char const* why)
        {
            float const gap = unit->GetExactDist2d(me);
            EndKite(why, gap);
            _runner.Stop(me);
            Still(unit);
            unit->CastSpell(unit, MoltenCoreKit::SPELL_FIRESWORN_CHANNEL, true);
            Fire("self-destruct", Acore::StringFormat("n={} why={} age={:.1f} gap={:.1f} health={:.0f}", _f.calls, why,
                _clock.AgeMs() / 1000.f, gap, unit->GetHealthPct()));
            Describe();
        }

        void Massive(Creature* unit)
        {
            GuidSet hits;
            for (Player* p : Raid(unit, Tune::kMassiveYd))
                hits.insert(p->GetGUID());

            Hit(hits, Tune::kMassivePct, SPELL_SCHOOL_FIRE, SPELL_MASSIVE_HIT, TAG_MASSIVE);
            ++_f.massives;
            AddFrenzy();
            uint32 const sealed = Heroic() ? Cracks() : 0;
            if (sealed)
            {
                // H2
                ++_f.sealed;
                Uncrack();
                Talk(EMOTE_SEALED);
            }

            Fire("massive-eruption", Acore::StringFormat("n={} hits={} gap={:.1f} sealed={} frenzy={}", _f.calls,
                hits.size(), unit->GetExactDist2d(me), sealed, Frenzy()));
            EndCalled();
            Blast(unit);
            Describe();
        }

        // ---- N4, N5: Eruption, Cracked ----

        void Kneel(Creature* unit)
        {
            ObjectGuid const guid = unit->GetGUID();
            if (IsKneeling(guid))
                return;

            Kneeler k;
            k.unit = guid;
            k.called = _clock.Active() && _called == guid && _clock.Kill();
            float const gap = unit->GetExactDist2d(me);
            if (k.called)
            {
                EndKite("killed", gap);
                _runner.Stop(me);
            }

            unit->RemoveAurasDueToSpell(MoltenCoreKit::SPELL_FIRESWORN_CHANNEL);
            Still(unit);
            unit->SetUnitFlag(UNIT_FLAG_NON_ATTACKABLE);
            unit->CastSpell(unit, MoltenCoreKit::SPELL_FIRESWORN_KNEEL, true);

            // Everyone but his tank steps out; the tank stays, so that he does, and is hit all the same (HitTank). The
            // registry's Tank is his victim alone: the other tank steps out too.
            BossMechanics::Eligibility others;
            others.roles = BossMechanics::Role::Healer | BossMechanics::Role::Damage;
            MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(unit), Tune::kEruptionYd,
                Ms(Tune::kKneelMs));
            ref.Damage(Scaled(Tune::kEruptionPct)).TankDamage(Scaled(Tune::kEruptionPct)).School(SPELL_SCHOOL_FIRE)
                .Spell(SPELL_ERUPTION_HIT).Eligible(others).ZTolerance(kEruptionZYd).Tag(TAG_ERUPTION);
            ref.OnResolve([this, guid](BossMechanics::ResolveResult const& r)
            {
                for (Kneeler& kneeler : _f.kneeling)
                    if (kneeler.unit == guid)
                    {
                        kneeler.landed = true;
                        kneeler.hits = r.hits;
                    }
            });
            k.circle = ref.Handle();
            _f.kneeling.push_back(k);
            Fire("kneel", Acore::StringFormat("called={} gap={:.1f} reach={}", k.called ? 1 : 0, gap,
                gap <= Tune::kEruptionYd ? 1 : 0));
            Describe();
        }

        void BurstKneelers(uint32 diff)
        {
            std::vector<Kneeler> due;
            std::erase_if(_f.kneeling, [diff, &due](Kneeler& k)
            {
                k.ms += diff;
                if (!k.landed && k.ms < Tune::kKneelMs + Tune::kKneelSlackMs)
                    return false;

                due.push_back(k);
                return true;
            });
            for (Kneeler const& k : due)
                Erupt(k);
        }

        void Erupt(Kneeler const& k)
        {
            Creature* unit = ObjectAccessor::GetCreature(*me, k.unit);
            if (!k.landed)
                Mechanic::Cancel(me, k.circle);

            if (k.called)
                EndCalled();

            if (!unit)
            {
                Fire("eruption-lost", Acore::StringFormat("called={}", k.called ? 1 : 0));
                Describe();
                return;
            }

            float const gap = unit->GetExactDist2d(me);
            Player* tank = me->GetVictim() ? me->GetVictim()->ToPlayer() : nullptr;
            bool const tankHit = tank && tank->IsAlive() && unit->GetExactDist2d(tank) <= Tune::kEruptionYd
                && std::find(k.hits.begin(), k.hits.end(), tank->GetGUID()) == k.hits.end();
            if (tankHit)
                Hit({ tank->GetGUID() }, Tune::kEruptionPct, SPELL_SCHOOL_FIRE, SPELL_ERUPTION_HIT,
                    TAG_ERUPTION_TANK);

            uint32 thrown = 0;
            std::vector<ObjectGuid> hits = k.hits;
            if (tankHit)
                hits.push_back(tank->GetGUID());

            for (ObjectGuid guid : hits)
                if (Player* p = ObjectAccessor::GetPlayer(*me, guid); p && p->IsAlive() && Knock(unit, p))
                    ++thrown;

            ++_f.eruptions;
            _f.caught += uint32(k.hits.size());
            AddFrenzy();
            bool const cracks = k.called && gap <= Tune::kEruptionYd;
            if (cracks)
            {
                ++_f.cracks;
                Crack();
            }
            else if (k.called)
                ++_f.missed;

            Fire("eruption", Acore::StringFormat("called={} gap={:.1f} hits={} tank={} thrown={} cracked={} stacks={} "
                "frenzy={}{}", k.called ? 1 : 0, gap, k.hits.size(), tankHit ? 1 : 0, thrown, cracks ? 1 : 0,
                Cracks(), Frenzy(), k.landed ? "" : " UNRESOLVED"));
            Blast(unit);
            Describe();
        }

        // Straight away from the blast, never out of the room.
        bool Knock(Creature* unit, Player* p) const
        {
            Vec2 const land = KnockLanding(Flat(unit), Flat(p));
            Position const at = Ground(land);
            if (!_room.Contains(land, at.GetPositionZ()))
                return false;

            p->KnockbackFrom(unit->GetPositionX(), unit->GetPositionY(),
                DungeonKit::PushSpeedXY(Tune::kKnockYd, Tune::kKnockSpeedZ), Tune::kKnockSpeedZ);
            return true;
        }

        // It bursts, and is gone.
        void Blast(Creature* unit)
        {
            unit->CastSpell(unit, SPELL_ERUPTION_LOOK, true);
            Release(unit);
            unit->KillSelf();
        }

        void EndCalled()
        {
            _clock.Stop();
            _called.Clear();
            DropBeam();
        }

        void Crack()
        {
            if (Heroic())
            {
                uint32 const now = MoltenCoreKit::AddTaken(me, SPELL_CRACKED_HEROIC, 1, kKey, Tune::kCrackedCeiling);
                _f.maxCracks = std::max(_f.maxCracks, now);
                if (now >= Tune::kCrackedCeiling)
                    Fire("cracked-ceiling", Acore::StringFormat("stacks={}", now));
                return;
            }

            // It does not stack: another one starts its 15 s again.
            MoltenCoreKit::AddTaken(me, SPELL_CRACKED, 1, kKey, 1);
            _f.maxCracks = 1;
        }

        void Uncrack()
        {
            me->RemoveAurasDueToSpell(SPELL_CRACKED);
            me->RemoveAurasDueToSpell(SPELL_CRACKED_HEROIC);
        }

        uint32 Cracks() const
        {
            return me->GetAuraCount(Heroic() ? SPELL_CRACKED_HEROIC : SPELL_CRACKED);
        }

        // ---- N8, H3: Frenzy, Quickening ----

        uint32 Frenzy() const { return me->GetAuraCount(SPELL_FRENZY); }

        void AddFrenzy()
        {
            uint32 const before = Frenzy();
            uint32 const now = DungeonKit::AddStacks(me, SPELL_FRENZY, 1, me, Tune::kFrenzyMax);
            if (now == before || !Heroic() || _clock.Step() != CallStep::March)
                return;

            if (Creature* unit = Called())
            {
                _runner.Chase().SetSpeed(unit, MarchSpeed(true, now));
                unit->CastSpell(unit, SPELL_QUICKENING, true);
            }
        }

        // ---- H4: Reforged ----

        void Reforge(char const* why)
        {
            ++_f.reforged;
            Talk(EMOTE_REFORGE);
            uint32 made = 0;
            for (std::size_t i = 0; i < kFireswornSpawns.size(); ++i)
            {
                float const turn = 2.f * float(M_PI) * float(i) / float(kFireswornSpawns.size());
                Vec2 const middle{ _pack.GetPositionX(), _pack.GetPositionY() };
                Position at = Ground(DungeonKit::Advance(middle, turn, Tune::kReforgeRingYd));
                at.SetOrientation(turn);
                Creature* unit = me->SummonCreature(NPC_FIRESWORN, at, TEMPSUMMON_CORPSE_TIMED_DESPAWN,
                    kReforgedCorpseMs);
                if (!unit)
                    continue;

                Enlist(unit);
                unit->CastSpell(unit, MoltenCoreKit::SPELL_FIRESWORN_RISE, true);
                ++made;
            }

            DoCastSelf(SPELL_SEPARATION_ANXIETY, true);     // the new ones know the fence too
            DropPackHold();
            Fire("reforge", Acore::StringFormat("why={} made={}", why, made));
            Describe();
        }

        // ---- N6, N7: Magma Shackles, Antimagic Pulse ----

        // His tank, who has to walk him, and whoever stands beside the called one.
        bool IsUrgent(Player const* p) const
        {
            if (p == me->GetVictim())
                return true;

            Creature* unit = Called();
            return unit && unit->GetExactDist2d(p) <= Tune::kShacklesNearYd;
        }

        void Shackles()
        {
            std::vector<Player*> const players = RandomPlayers(me, kSlot, Targets(Tune::kShacklesPer));
            uint32 urgent = 0;
            for (Player* p : players)
            {
                bool const first = IsUrgent(p);
                DoCast(p, first ? SPELL_SHACKLES_URGENT : SPELL_SHACKLES, true);
                urgent += first;
            }

            _f.shackles += uint32(players.size());
            Fire("shackles", Acore::StringFormat("targets={} urgent={}", players.size(), urgent));
        }

        // The bots' dispel list goes by spell: who has come to need it first gets the other one for the time left.
        void Urge()
        {
            for (Player* p : Raid(me, kZoneYd))
            {
                Aura const* old = p->GetAura(SPELL_SHACKLES, me->GetGUID());
                if (!old || !IsUrgent(p))
                    continue;

                int32 const left = old->GetDuration();
                p->RemoveAurasDueToSpell(SPELL_SHACKLES);
                if (Aura* now = me->AddAura(SPELL_SHACKLES_URGENT, p))
                    now->SetDuration(left);
            }
        }

        void Pulse()
        {
            DoCastSelf(SPELL_PULSE_LOOK, true);
            GuidSet hits;
            for (Player* p : Raid(me, kZoneYd))
                hits.insert(p->GetGUID());

            Hit(hits, Tune::kPulsePct, SPELL_SCHOOL_ARCANE, SPELL_PULSE_HIT, TAG_PULSE);
            ++_f.pulses;
            Fire("pulse", Acore::StringFormat("hits={}", hits.size()));
        }

        // ---- the beam ----

        // Two stalkers hold it: a unit that channels stands still, and he and it both move.
        void ShowBeam(Creature* unit)
        {
            DropBeam();
            std::array<Creature*, 2> ends{};
            std::array<Unit*, 2> const on{ unit, me };
            for (std::size_t i = 0; i < ends.size(); ++i)
                if (Creature* end = me->SummonCreature(MoltenCoreKit::NPC_KIT_STALKER, on[i]->GetPosition(),
                    TEMPSUMMON_MANUAL_DESPAWN))
                {
                    end->SetReactState(REACT_PASSIVE);
                    end->SetSpeed(MOVE_RUN, 2.f);
                    end->GetMotionMaster()->MoveFollow(on[i], 0.f, 0.f);
                    ends[i] = end;
                    _beam[i] = end->GetGUID();
                }

            if (ends[0] && ends[1])
                ends[0]->CastSpell(ends[1], MoltenCoreKit::SPELL_CHAIN_LOOK, true);
        }

        void DropBeam()
        {
            for (ObjectGuid& guid : _beam)
            {
                if (Creature* end = guid ? ObjectAccessor::GetCreature(*me, guid) : nullptr)
                    end->DespawnOrUnsummon();

                guid.Clear();
            }
        }

        // ---- the bots: the pack and he ----

        // The marker the kite keeps to follows the real pack, whoever holds it. Until the first call it is still being
        // gathered.
        void FollowPack()
        {
            if (FightMs() < Tune::kCallFirstMs)
                return;

            std::vector<Creature*> const pack = Uncalled();
            if (pack.empty())
                return;

            Vec2 middle;
            for (Creature* unit : pack)
            {
                middle.x += unit->GetPositionX() / float(pack.size());
                middle.y += unit->GetPositionY() / float(pack.size());
            }

            if (Distance(middle, { _pack.GetPositionX(), _pack.GetPositionY() }) <= Tune::kPackMovedYd)
                return;

            _pack = Ground(middle);
            if (Creature* marker = _marker ? ObjectAccessor::GetCreature(*me, _marker) : nullptr)
                marker->NearTeleportTo(_pack.GetPositionX(), _pack.GetPositionY(), _pack.GetPositionZ(), 0.f);
        }

        // Where he goes between two calls; nullopt: he stands well, or a call is out.
        std::optional<Vec2> RestSpot() const
        {
            if (_clock.Active())
                return std::nullopt;

            Position const home = me->GetHomePosition();
            return BossRest({ _pack.GetPositionX(), _pack.GetPositionY() }, Flat(me),
                { home.GetPositionX(), home.GetPositionY() }, [this](Vec2 at)
            {
                return _room.Contains(at, Ground(at).GetPositionZ());
            });
        }

        // One Firesworn's tank walks the pack: all of them follow him. Both holds end by themselves. The tank role
        // keeps them from being ground that the others leave; who parks never asks it.
        void RenewHolds()
        {
            BossMechanics::Eligibility tanks;
            tanks.roles = BossMechanics::Role::Tank;
            if (!_f.packHold)
                for (Creature* unit : Uncalled())
                {
                    Player* tank = unit->GetVictim() ? unit->GetVictim()->ToPlayer() : nullptr;
                    if (!tank || tank == me->GetVictim() || !tank->HasTankSpec())
                        continue;

                    MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(Ground({ Tune::kPackX,
                        Tune::kPackY })), Tune::kPackHoldYd, Ms(Tune::kHoldMs));
                    ref.Park(unit).NoTelegraph().Eligible(tanks).Within(FloorBounds(kSlot)).Tag(TAG_PACK_HOLD);
                    _f.packHold = ref.Handle();
                    _f.packHoldAt = FightMs();
                    break;
                }

            if (!_f.bossHold)
                if (std::optional<Vec2> const at = RestSpot())
                {
                    MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(Ground(*at)), Tune::kBossHoldYd,
                        Ms(Tune::kHoldMs));
                    ref.Park(me).NoTelegraph().Eligible(tanks).Within(FloorBounds(kSlot)).Tag(TAG_BOSS_HOLD);
                    _f.bossHold = ref.Handle();
                    _f.bossHoldAt = FightMs();
                }
        }

        void DropPackHold()
        {
            if (_f.packHold)
                Mechanic::Cancel(me, _f.packHold);
            _f.packHold = {};
        }

        void DropBossHold()
        {
            if (_f.bossHold)
                Mechanic::Cancel(me, _f.bossHold);
            _f.bossHold = {};
        }

        void DropHolds()
        {
            DropPackHold();
            DropBossHold();
        }

        // The called one, then him; nobody hits the pack, and nobody a kneeling one. The other tank has them all but
        // the called one, which no taunt turns.
        void Describe()
        {
            using BossMechanics::IgnoreEntry;
            using BossMechanics::TargetEntry;
            using BossMechanics::Who;

            BossMechanics::Descriptor d;
            d.targets.emplace_back(uint32(NPC_GARR), int8(3), Who::Dps);
            d.targets.emplace_back(uint32(NPC_FIRESWORN), int8(2), Who::AssistTank);
            for (Creature* unit : Living())
            {
                uint64 const raw = unit->GetGUID().GetRawValue();
                if (IsKneeling(unit->GetGUID()))
                    d.ignores.push_back(IgnoreEntry::ForUnit(raw));
                else if (Spoken(unit->GetGUID()))
                {
                    d.targets.push_back(TargetEntry::ForUnit(raw, 5, Who::Dps));
                    d.ignores.push_back(IgnoreEntry::ForUnit(raw).For(Who::AssistTank));
                }
                else
                    d.ignores.push_back(IgnoreEntry::ForUnit(raw).For(Who::Dps));
            }

            d.dispels.emplace_back(uint32(SPELL_SHACKLES_URGENT), uint8(3), true);
            d.dispels.emplace_back(uint32(SPELL_SHACKLES), uint8(1));
            d.phase = uint32(_clock.Step());
            Mechanic::Describe(me, std::move(d));
        }

        // ---- the bots: the kite (plan A; DrillMoltenCore.cpp's npc_mcore_drill_kite on the real march) ----

        void UpdateKite(Creature* unit, uint32 diff)
        {
            _k.tickMs += diff;
            if (_k.tickMs < Tune::kKiteTickMs)
                return;

            uint32 const step = _k.tickMs;
            _k.tickMs = 0;
            float const gap = unit->GetExactDist2d(me);
            float const pack = me->GetExactDist2d(&_pack);
            _k.nearest = std::min(_k.nearest, gap);
            _k.packNearest = std::min(_k.packNearest, pack);
            _k.packFarthest = std::max(_k.packFarthest, pack);
            if (pack > Tune::kFenceYd && !_k.fence && !Uncalled().empty())
            {
                _k.fence = true;
                ++_f.fences;
                Fire("fence", Acore::StringFormat("pack={:.1f}", pack));
            }

            float const left = KillForecast(_clock.AgeMs() / 1000.f, unit->GetHealthPct() / 100.f);
            Walk(unit, gap, left, step);
            Trace(unit, gap, left);
        }

        void Walk(Creature* unit, float gap, float left, uint32 step)
        {
            Unit* victim = me->GetVictim();
            bool const walk = victim && KiteWalks(_k.walking, gap, _runner.Chase().Speed(), left);
            if (!walk)
            {
                StopWalk();
                return;
            }

            _k.walking = true;
            _k.walkMs += step;
            if (_k.hint && _k.told == victim->GetGUID())
                return;

            if (_k.hint)
                Mechanic::Cancel(me, _k.hint);      // a taunt: the order goes to the new one

            _k.told = victim->GetGUID();
            BossMechanics::Eligibility tank;
            tank.carriers.insert(_k.told);
            tank.playersOnly = true;
            BossMechanics::Flee::Spec flee = BossMechanics::Flee::Spec().Leg(Tune::kKiteLegYd)
                .Band(Tune::kKiteFleeNearYd, Tune::kKiteFleeFarYd);
            flee.Toward({ _marker.GetRawValue() });
            _k.hint = Mechanic::Circle(me, BossMechanics::Anchor(unit), Tune::kTouchYd + 3.f, 0ms)
                .Persistent(Ms(Tune::kFuseMs), 500ms).Eligible(tank).NoTelegraph().Flee(flee)
                .Within(KiteBounds()).Tag(TAG_KITE).Handle();
        }

        // One area: a second one would add to it, not cut it down (KiteFloor). His tank only: the others keep the room.
        BossMechanics::SpotBounds KiteBounds() const
        {
            Vec2 const pack{ _pack.GetPositionX(), _pack.GetPositionY() };
            return BoundsOf(Arena(ArenaRegion::Polygon(KiteFloor(_room, pack), _room.regions.front().zMin,
                _room.regions.front().zMax))).For(BossMechanics::BoundsFor::Tank);
        }

        void StopWalk()
        {
            if (_k.hint)
                Mechanic::Cancel(me, _k.hint);
            _k.hint = {};
            _k.walking = false;
        }

        // One line a call: `how` it ended (killed, touch, fuse, lost). `killed` with a gap of 5 to 15 yd is the window.
        void EndKite(char const* how, float gap)
        {
            StopWalk();
            if (!_k.open)
                return;

            _k.open = false;
            Fire("kite", Acore::StringFormat("call={} speed={:.2f} {} at={:.2f} gap={:.1f} nearest={:.1f} "
                "pack={:.1f}-{:.1f} walked={:.1f}", _f.calls, _runner.Chase().Speed(), how, _clock.AgeMs() / 1000.f,
                gap, std::min(_k.nearest, gap), std::min(_k.packNearest, _k.packFarthest), _k.packFarthest,
                _k.walkMs / 1000.f));
        }

        // Once a second of a march: where he, his tank and the called one are (from the pack's middle), what the tank
        // was told, what his brain made of it, and whether the floor carries it. The drill's line, with the forecast.
        void Trace(Creature* unit, float gap, float left)
        {
            uint32 const at = _clock.AgeMs();
            if (_k.tracedAt && at < _k.tracedAt + 1000)
                return;

            _k.tracedAt = std::max<uint32>(at, 1);
            Unit* victim = me->GetVictim();
            if (!victim)
            {
                Fire("trace", Acore::StringFormat("call={} at={:.1f} gap={:.1f} no victim", _f.calls, at / 1000.f,
                    gap));
                return;
            }

            auto off = [this](float x, float y)
            {
                return Acore::StringFormat("({:.1f},{:.1f})", x - _pack.GetPositionX(), y - _pack.GetPositionY());
            };
            bool const moving = victim->movespline->Initialized() && !victim->movespline->Finalized();
            std::string line = Acore::StringFormat("call={} at={:.1f} gap={:.1f} health={:.0f} left={:.1f} walk={} "
                "boss={} marcher={} tank={} {} lead={:.1f} told={} moving={}", _f.calls, at / 1000.f, gap,
                unit->GetHealthPct(), left, _k.walking ? 1 : 0, off(me->GetPositionX(), me->GetPositionY()),
                off(unit->GetPositionX(), unit->GetPositionY()), victim->GetName(),
                off(victim->GetPositionX(), victim->GetPositionY()), me->GetExactDist2d(victim),
                _k.hint && _k.told == victim->GetGUID() ? 1 : 0, moving ? 1 : 0);
            if (moving)
            {
                G3D::Vector3 const end = victim->movespline->FinalDestination();
                line += Acore::StringFormat(" to={}", off(end.x, end.y));
            }

            std::optional<BossMechanics::Geo::Vec3> order;
#if BOSS_MECHANICS_WITH_BOTS
            Player* player = victim->ToPlayer();
            PlayerbotAI* botAI = player ? GET_PLAYERBOT_AI(player) : nullptr;
            if (BossMechanics::MechanicBotState const* st = botAI ? BossMechanics::BotBrain::StateOf(botAI) : nullptr)
            {
                static constexpr char const* kOutcomes[] = { "safe", "move", "grace", "fallback", "nopath" };
                std::size_t const outcome = std::size_t(st->plan.outcome);
                line += Acore::StringFormat(" bot={} plan={} violated={} target={}", BossMechanics::ModeName(st->mode),
                    outcome < std::size(kOutcomes) ? kOutcomes[outcome] : "?", uint32(st->plan.violated),
                    off(st->plan.target.x, st->plan.target.y));
                // The leg the bot was given.
                if (_k.hint)
                    for (BossMechanics::Solver::Region const& region : st->input.regions)
                        if (region.id == _k.hint.id && !region.poses.empty())
                            order = BossMechanics::Geo::Vec3{ region.poses.front().x, region.poses.front().y,
                                region.poses.front().z };
            }
#endif
            if (order)
            {
                BossMechanics::Geo::Vec3 const from{ victim->GetPositionX(), victim->GetPositionY(),
                    victim->GetPositionZ() };
                BossMechanics::NavOracle nav(victim);
                BossMechanics::Geo::Vec3 spot = *order;
                std::vector<BossMechanics::Geo::Vec3> path;
                bool const floor = nav.Walkable(spot);
                float way = 0.f;
                if (floor && nav.Find(from, spot, path))
                    for (std::size_t i = 1; i < path.size(); ++i)
                        way += std::hypot(path[i].x - path[i - 1].x, path[i].y - path[i - 1].y);

                line += Acore::StringFormat(" order={} away={:.1f} floor={} way={:.1f}", off(order->x, order->y),
                    std::hypot(order->x - from.x, order->y - from.y), floor ? 1 : 0, way);
            }

            Fire("trace", line);
        }

        Fight _f;
        Kite _k;
        CallClock _clock;
        MoltenCoreKit::FixatedRunner _runner;
        Arena _room;
        DungeonKit::ArenaGuard _arena;
        std::vector<ObjectGuid> _sworn;         // this fight's, the reforged ones too
        std::array<ObjectGuid, 2> _beam;
        ObjectGuid _called;
        ObjectGuid _marker;
        Position _pack;                         // the pack's middle
        uint32 _idleMs = 0;
        bool _holds = false;
    };

    // ---- a Firesworn ----

    struct npc_garr_firesworn_rework : public ScriptedAI
    {
        explicit npc_garr_firesworn_rework(Creature* creature) : ScriptedAI(creature),
            _instance(creature->GetInstanceScript()) { }

        void Reset() override
        {
            _guard.Reset();
            me->SetReactState(REACT_AGGRESSIVE);
            me->RemoveUnitFlag(UNIT_FLAG_NON_ATTACKABLE);
            me->SetControlled(false, UNIT_STATE_ROOT);
        }

        // Whoever is pulled first pulls them all: he brings the rest.
        void JustEngagedWith(Unit* who) override
        {
            ScriptedAI::JustEngagedWith(who);
            DungeonKit::LinkPull(Garr(), who);
        }

        void AttackStart(Unit* who) override
        {
            boss_garr_rework const* boss = Boss();
            if (!boss || !boss->Spoken(me->GetGUID()))
                ScriptedAI::AttackStart(who);
        }

        // It leaves the fight with him, never alone.
        void EnterEvadeMode(EvadeReason why) override
        {
            boss_garr_rework const* boss = Boss();
            if (boss && boss->HoldsPack() && me->IsAlive())
            {
                DoZoneInCombat(nullptr, kZoneYd);
                return;
            }

            ScriptedAI::EnterEvadeMode(why);
        }

        void DamageTaken(Unit* attacker, uint32& damage, DamageEffectType type, SpellSchoolMask mask) override
        {
            ScriptedAI::DamageTaken(attacker, damage, type, mask);
            boss_garr_rework* boss = Boss();
            if (!boss || !boss->HoldsPack())
                return;

            if (boss->IsKneeling(me->GetGUID()))
                damage = 0;
            else
                _guard.Intercept(me, damage, [this, boss] { boss->FireswornDown(me->GetGUID()); });
        }

        void UpdateAI(uint32 /*diff*/) override
        {
            NoAssist(me);
            boss_garr_rework const* boss = Boss();
            if (boss && boss->Spoken(me->GetGUID()))
                return;

            if (UpdateVictim())
                DoMeleeAttackIfReady();
        }

    private:
        Creature* Garr() const
        {
            return _instance ? _instance->GetCreature(kSlot) : nullptr;
        }

        boss_garr_rework* Boss() const
        {
            Creature* garr = Garr();
            return garr && garr->IsAIEnabled ? dynamic_cast<boss_garr_rework*>(garr->AI()) : nullptr;
        }

        InstanceScript* _instance;
        DungeonKit::LethalGuard _guard;
    };

    // ---- .dbtest mc garr ----

    boss_garr_rework* Fighting(ChatHandler* handler)
    {
        Creature* boss = McTest::FindBoss(handler, NPC_GARR);
        if (!boss)
            return nullptr;

        boss_garr_rework* ai = dynamic_cast<boss_garr_rework*>(boss->AI());
        if (!ai || !ai->TestFight())
        {
            handler->SendErrorMessage("{}", ai ? "Garr is not in a fight."
                : "Garr is not running boss_garr_rework (check the ScriptName).");
            return nullptr;
        }

        return ai;
    }

    template <void (boss_garr_rework::*Act)()>
    bool HandleAct(ChatHandler* handler)
    {
        boss_garr_rework* ai = Fighting(handler);
        if (!ai)
            return false;

        (ai->*Act)();
        handler->PSendSysMessage("{}", ai->TestState());
        return true;
    }

    template <void (boss_garr_rework::*Act)(uint32)>
    bool HandleStacks(ChatHandler* handler, uint32 stacks)
    {
        boss_garr_rework* ai = Fighting(handler);
        if (!ai)
            return false;

        (ai->*Act)(std::min(stacks, Tune::kCrackedCeiling));
        handler->PSendSysMessage("{}", ai->TestState());
        return true;
    }

    bool HandleState(ChatHandler* handler)
    {
        boss_garr_rework const* ai = Fighting(handler);
        if (!ai)
            return false;

        handler->PSendSysMessage("{}", ai->TestState());
        return true;
    }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "", McTest::BossRun<kSlot>, SEC_GAMEMASTER, Console::No },
            { "info", McTest::BossInfo<kSlot>, SEC_GAMEMASTER, Console::No },
            { "state", HandleState, SEC_GAMEMASTER, Console::No },
            { "call", HandleAct<&boss_garr_rework::TestCall>, SEC_GAMEMASTER, Console::No },
            { "touch", HandleAct<&boss_garr_rework::TestTouch>, SEC_GAMEMASTER, Console::No },
            { "down", HandleAct<&boss_garr_rework::TestDown>, SEC_GAMEMASTER, Console::No },
            { "reforge", HandleAct<&boss_garr_rework::TestReforge>, SEC_GAMEMASTER, Console::No },
            { "shackles", HandleAct<&boss_garr_rework::TestShackles>, SEC_GAMEMASTER, Console::No },
            { "pulse", HandleAct<&boss_garr_rework::TestPulse>, SEC_GAMEMASTER, Console::No },
            { "crack", HandleStacks<&boss_garr_rework::TestCrack>, SEC_GAMEMASTER, Console::No },
            { "frenzy", HandleStacks<&boss_garr_rework::TestFrenzy>, SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_garr_rework()
{
    RegisterDungeonReworkCreatureAI(boss_garr_rework, kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_garr_firesworn_rework, kInstanceScriptName);
    McTest::RegisterBoss(kBossKeys[kSlot], TestCommands());
}
