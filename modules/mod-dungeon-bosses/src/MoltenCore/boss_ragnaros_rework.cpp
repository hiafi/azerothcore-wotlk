/*
 * mod-dungeon-bosses, Molten Core D10: Ragnaros (11502, boss_ragnaros_rework), his Sons of Flame (12143), the Living
 * Meteors and the Molten Elementals. Build spec: docs/dungeons/molten-core-ragnaros-rework.md; HANDOFF 3.6, 3.7, 3.12,
 * section 10 (#16 to #29). Numbers and rules in RagnarosLogic.h; data in apps/dbc-tools
 * source/npcs/molten_core/ragnaros.py; texts, addon rows and the hammer object in rev_ragnaros_molten_core.sql.
 * McRaidBossAI does the health per player, the pull, evade and kill lines, the reset, the carried brands and the
 * embers. He is rooted in his pool and only turns.
 *
 * The beats stand on the fight's clock from the pull to the end; one that falls while he is under the lava is dropped.
 *   N1  Sulfuras Smash, 0:10 / 30: a marked player's circle for 1.2 s, then it stays 1.8 s; 10 yd, 60% (heroic 70%).
 *       Three Lava Waves roll out of it (50%, thrown along), and he takes 20% more while the hammer stands 8 s.
 *   N2  Magma Trap, 0:17 / 25: a random player's spot, armed after 2 s and for good. Whoever touches it is launched
 *       and the raid takes 25%. The off tank is offered one at a time.
 *   N3  Wrath, 0:05 / 25: 1 per 5 players, 2 s, 6 yd, 40%, everyone in it thrown 20 yd from him. While two bands are
 *       about to burn it waits until they have (WrathSlot, ruling R1), or is left out (WrathDropped). Hand, 0:22 /
 *       25: the same to everyone within 25 yd for 30%. Landing in lava burns.
 *   N4  Burning Wound: a stack a melee hit; the tanks trade at 4.
 *   N5  Splitting Blow, 1:30 and 3:35: 80% at one of three spots after 4 s, then he goes under and the Sons run for the
 *       hammer; each one there is a Supernova. He is back when none is left or after 35 s, one stage further on.
 *   N6  Engulfing Flames, stage 2 on, at 0:24 of each half minute: one band of three, two in stage 3 (heroic: from
 *       stage 2); near and middle together are marked 7 s, any other 3 s; two minutes into stage 3 every band, every
 *       6 s. From stage 2 on the bots have their places (HeldPlaces, ruling R2).
 *   Magma Blast (stock): 60% on his target every 4 s while nobody is in melee.
 *   H7  Molten Seeds, stage 3, every 45 s. H8 Living Meteors at the start of stages 2 and 3. H9 a blow throws them, and
 *       a trap on a meteor's flight takes both.
 *
 * It also holds the registry of RagnarosFight.h: the AI is the RagnarosFight, and a hard mode pull gets the package.
 *
 * Every firing logs one line "mc ragnaros <mechanic> ..."; the end logs the counters.
 * `.dbtest mc ragnaros info|state|hardmode|smash|trap|clear|wrath|hand|split|flames|wall|seeds|meteor|blast`.
 *
 * Mirrored stock code (AGENTS.md credit rule): boss_ragnaros.cpp's intro tail, submerge and emerge, the facing at his
 * death and the melee check of Magma Blast.
 */

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "Brands.h"
#include "BrandsLogic.h"
#include "Chat.h"
#include "ChatCommand.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitFields.h"
#include "DungeonKitRingLogic.h"
#include "GameObject.h"
#include "InstanceScript.h"
#include "Map.h"
#include "MechanicClearBehind.h"
#include "MechanicControlRules.h"
#include "MechanicDescriptor.h"
#include "MechanicProviders.h"
#include "MoltenCoreKit.h"
#include "MoltenCoreRework.h"
#include "MoltenCoreShared.h"
#include "MoltenCoreTestCommand.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "RagnarosFight.h"
#include "RagnarosLead.h"
#include "RagnarosLogic.h"
#include "Random.h"
#include "ScriptedCreature.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

using namespace Acore::ChatCommands;

namespace
{
    using namespace McRagnaros;
    using BossMechanics::Anchor;
    using BossMechanics::MechanicHandle;
    using BossMechanics::MechanicRef;

    constexpr uint8 kSchoolFire = 2;
    constexpr uint32 kFaceEveryMs = 250;
    constexpr uint32 kSonPollMs = 250;
    constexpr uint32 kLookMs = 3000;
    constexpr uint32 kSonPoint = 1;
    constexpr uint32 kLeadPollMs = 250;
    constexpr uint32 kAllPlayers = 80;
    constexpr uint32 kTrapBusyMs = 3000;            // no trap is offered this close before a Smash
    constexpr float kTrapZYd = 4.f;
    // A named cast with InterruptFlags 0 that a school lockout does not refuse.
    constexpr TriggerCastFlags kBarFlags = TRIGGERED_IGNORE_GCD;

    Milliseconds Ms(uint32 ms)
    {
        return Milliseconds(ms);
    }

    // In the air from a knockback.
    bool Tossed(Unit const* unit)
    {
        return unit->GetMotionMaster()->GetMotionSlotType(MOTION_SLOT_CONTROLLED) == EFFECT_MOTION_TYPE;
    }

    static_assert(kSonControls == (BossMechanics::ControlBit(BossMechanics::ControlKind::Slow)
        | BossMechanics::ControlBit(BossMechanics::ControlKind::Stun)));

    static_assert(kSonsControlled <= BossMechanics::Control::kMaxUnits);

    enum class Pose : uint8
    {
        Up,
        Raising,        // the 4 s of a Splitting Blow
        Down            // under the lava
    };

    enum class Intro : uint8
    {
        Waiting,        // Majordomo's scene has him
        Say,
        Fight,
        Done
    };

    struct Trap
    {
        uint32 id = 0;
        uint32 circle = 0;                          // in the hazard set (0: offered to the off tank)
        Position at;
        uint32 armsAt = 0;
        ObjectGuid look;
    };

    struct Meteor
    {
        ObjectGuid body;
        std::unique_ptr<MoltenCoreKit::FixatedRunner> run = std::make_unique<MoltenCoreKit::FixatedRunner>();
        LedMeteor led;                              // a hunted bot leads it in front of a trap
        ObjectGuid last;                            // whom it touched last
        uint32 restUntil = 0;
        uint32 doomedAt = kNever;                   // thrown onto a trap: it reaches it then
        uint32 trap = 0;
    };

    struct Son
    {
        ObjectGuid guid;
        float speed = 0.f;
        uint32 aimMs = 0;
    };

    struct Flying
    {
        ObjectGuid who;
        uint32 landsAt = 0;
        bool lava = false;
    };

    struct WrathLanding
    {
        ObjectGuid carrier;
        Position at;
        std::vector<ObjectGuid> hits;
    };

    // Everything one fight owns, reset as one value at the pull and at the end.
    struct FightState
    {
        BeatClock clock;
        Pose pose = Pose::Up;
        uint32 stage = 1;
        uint32 stageAt = 0;
        bool stopped = false;                       // StopStages: the hard mode phase
        uint32 busyUntil = 0;
        std::vector<Flying> flying;
        std::vector<MechanicHandle> tracked;

        ObjectGuid smashOn;                         // N1
        Position smashAt;
        uint32 smashLocksAt = kNever;
        uint32 smashLandsAt = kNever;
        MechanicHandle smash;
        std::vector<MechanicHandle> waves;
        std::vector<std::pair<ObjectGuid, float>> swept;        // hit by a wave: thrown at the next update
        Position hammerAt;
        uint32 hammerUntil = 0;

        std::vector<Trap> traps;                    // N2
        MechanicHandle trapSet;
        uint32 trapIds = 0;
        uint32 trapPollMs = 0;
        uint32 lastTrapAt = 0;
        uint32 offered = 0;
        ObjectGuid offeredTo;
        uint32 offerEnds = 0;
        MechanicHandle offer;

        std::vector<MechanicHandle> wrath;          // N3
        std::vector<WrathLanding> landed;
        uint32 wrathUntil = 0;
        GuidSet wrathOn;                            // who carries the last Wrath's circles
        uint32 wrathDue = kNever;                   // one that waits for the fire
        AimedThrow aim;
        MechanicHandle handHint;
        MechanicHandle handDrawn;
        bool handWarned = false;

        std::vector<ObjectGuid> wounded;            // N4

        uint32 splits = 0;                          // N5
        int lastSpot = -1;
        Position buried;
        uint32 splitLandsAt = kNever;
        uint32 emergesAt = kNever;
        HeldPlaces melee{ Floor::Job::Melee };      // R2, stage 2 on
        HeldPlaces healers{ Floor::Job::Healer };
        HeldPlaces ranged{ Floor::Job::Ranged };
        bool victimAtMouth = false;                 // or the healers are not held there
        uint32 wavesUntil = 0;
        uint32 handUntil = 0;                       // from the bots' look behind them to the throws' end
        MechanicHandle split;
        ObjectGuid sulfuras;
        std::vector<Son> sons;
        std::vector<GroupSon> groupSons;
        uint32 sonMs = 0;

        uint32 burning = 0;                         // N6: the bands marked now
        uint32 lastBands = 0;
        uint32 burnsAt = kNever;
        std::vector<MechanicHandle> flames;
        uint32 nearBurnedAt = kNever;
        uint32 wallAt = kNever;

        uint32 aloneMs = 0;                         // Magma Blast
        bool blastYelled = false;

        MechanicHandle pile;                        // H7
        MechanicHandle seedSet;
        bool seedsCalled = false;
        std::vector<Position> seeds;
        uint32 seedsAt = kNever;

        bool meteorsDue = false;                    // H8: a stage begins, once he has a target again
        std::vector<Position> falling;
        std::vector<MechanicHandle> falls;
        uint32 fallsAt = kNever;
        std::vector<Meteor> meteors;
        uint32 leadMs = 0;
        std::vector<std::pair<ObjectGuid, ObjectGuid>> touched;     // a meteor and whom it reached

        uint32 faceMs = 0;

        uint32 smashes = 0;
        uint32 waveHits = 0;
        uint32 trapsLaid = 0;
        uint32 trapsTripped = 0;
        uint32 trapsCleared = 0;
        uint32 throws = 0;
        uint32 lavaLandings = 0;
        uint32 flameHits = 0;
        uint32 novas = 0;
        uint32 sonsKilled = 0;
        uint32 blasts = 0;
        uint32 seedHits = 0;
        uint32 touches = 0;
        uint32 meteorsThrown = 0;
        uint32 meteorsBroken = 0;
        uint32 meteorsLed = 0;
        uint32 linedUp = 0;
        uint32 aimedAgain = 0;
        uint32 walls = 0;
        uint32 wrathsDropped = 0;
    };

    struct boss_ragnaros_rework : public MoltenCoreKit::McRaidBossAI, public RagnarosFight
    {
        explicit boss_ragnaros_rework(Creature* creature) : McRaidBossAI(creature, kSlot)
        {
            me->SetCombatMovement(false);
            _arena.Configure(ArenaFor(kSlot), LeashOptions(kBossKeys[kSlot]));
        }

        // ---- RagnarosFight ------------------------------------------------------------------------------------------

        Creature* Ragnaros() override { return me; }
        DungeonKit::RaidBossAI& Frame() override { return *this; }
        SevenRunesPackage* Package() override { return _package.get(); }
        MoltenCoreKit::BrandDirector& Brands() override { return McRaidBossAI::Brands(); }

        std::vector<Player*> FightPlayers() override
        {
            std::vector<Player*> out = Raid();
            std::erase_if(out, [this](Player const* p) { return OutOfPlay(p); });
            return out;
        }

        std::optional<Hammer> HammerInFloor() const override
        {
            uint32 const now = FightMs();
            if (now >= _f.hammerUntil)
                return std::nullopt;

            return Hammer{ _f.hammerAt, Tune::kSmashYd, _f.hammerUntil - now };
        }

        uint32 NextSmashAtMs() const override
        {
            // A marked one has left the clock already.
            if (_f.smashLandsAt != kNever)
                return _f.smashLandsAt;
            if (_f.smashLocksAt != kNever)
                return _f.smashLocksAt + Tune::kSmashLockMs;
            return _f.clock.NextAt(Beat::Smash) + Tune::kSmashFollowMs + Tune::kSmashLockMs;
        }

        void StopStages(char const* why) override
        {
            if (_f.stopped)
                return;

            _f.stopped = true;
            if (_f.pose == Pose::Down)
                Surface(true);
            else if (_f.pose == Pose::Raising)
                me->InterruptNonMeleeSpells(false);
            _f.pose = Pose::Up;
            _f.splitLandsAt = kNever;
            _f.emergesAt = kNever;
            Drop(_f.split);
            // No fire to wait for any more.
            if (_f.wrathDue != kNever)
                _f.wrathDue = FightMs();
            DropFlames();
            DropSeeds();
            DropSons();
            while (!_f.traps.empty())
                RemoveTrap(_f.traps.back().id, false);
            Drop(_f.trapSet);
            _f.meteorsDue = false;
            _f.falling.clear();
            _f.fallsAt = kNever;
            DropAll(_f.falls);
            for (Meteor& m : _f.meteors)
                BurnOut(m);
            _f.meteors.clear();
            _f.touched.clear();
            summons.DespawnEntry(NPC_MOLTEN_ELEMENTAL);
            RefreshDescriptor();
            Log("stages-stopped", why ? why : "");
        }

        bool StagesStopped() const override { return _f.stopped; }
        uint32 Stage() const override { return _f.stage; }
        bool Submerged() const override { return _f.pose == Pose::Down; }

        void SetBar(uint32 healthPerPlayer) override
        {
            // As the frame sets the first one at the pull.
            DungeonKit::RaidCount::ApplyHealth(me, DungeonKit::RaidCount::HealthFor(Held(),
                DungeonKit::Raid::ScaledPerPlayer(healthPerPlayer, HealthScalePct())));
            me->SetFullHealth();
            Log("bar", Acore::StringFormat("health={} per_player={}", me->GetMaxHealth(), healthPerPlayer));
        }

        Creature* Summon(uint32 entry, Position const& at, uint32 despawnMs = 0, bool zoneInCombat = true) override
        {
            Creature* summon = me->SummonCreature(entry, at, despawnMs ? TEMPSUMMON_TIMED_DESPAWN
                : TEMPSUMMON_MANUAL_DESPAWN, despawnMs);
            if (summon && zoneInCombat && summon->IsAIEnabled)
                DoZoneInCombat(summon);
            return summon;
        }

        void Track(MechanicHandle handle) override
        {
            if (handle)
                _f.tracked.push_back(handle);
        }

        void RefreshDescriptor() override { Describe(); }

        void Log(char const* mechanic, std::string const& detail = {}) override { McRaidBossAI::Log(mechanic, detail); }

        // ---- `.dbtest mc ragnaros <mechanic>`: now, beside the clock ------------------------------------------------

        void TestSmash() { Smash(); }
        void TestTrap() { LayTrap(); }
        void TestClear()
        {
            _f.lastTrapAt = 0;
            OfferTrap(true);
        }
        void TestWrath() { Wrath(); }
        void TestHand()
        {
            _f.handWarned = true;
            HandLands();
        }
        void TestSplit() { Split(); }
        void TestFlames() { Flames(std::max<uint32>(1, BandsAtOnce(_f.stage, Heroic())), true); }
        void TestWall() { _f.wallAt = FightMs(); }
        void TestSeeds()
        {
            _f.seedsCalled = true;
            Seeds();
        }
        void TestMeteor() { Meteors(1); }
        void TestBlast() { Blast(); }

        std::string FightLine() const
        {
            uint32 const now = FightMs();
            std::string next;
            for (Beat const beat : { Beat::Wrath, Beat::Smash, Beat::Trap, Beat::Hand, Beat::Split, Beat::Flames })
            {
                uint32 const at = _f.clock.NextAt(beat);
                next += Acore::StringFormat("{} {} ", BeatName(beat), at == kNever ? std::string("-")
                    : Acore::StringFormat("{}s", at > now ? (at - now) / 1000 : 0));
            }
            return Acore::StringFormat("ragnaros: stage {} pose {} stopped {} package {} next {}| traps {} meteors {} "
                "sons {} flying {} hammer {}ms wall {} | {}", _f.stage, uint32(_f.pose), _f.stopped ? 1 : 0,
                _package ? 1 : 0, next, _f.traps.size(), _f.meteors.size(), _f.sons.size(), _f.flying.size(),
                _f.hammerUntil > now ? _f.hammerUntil - now : 0, _f.wallAt == kNever ? 0 : 1, Counters());
        }

        // ---- engine hooks the frame leaves free ---------------------------------------------------------------------

        // Majordomo's scene ended.
        void DoAction(int32 action) override
        {
            if (action == ACTION_FINISH_RAGNAROS_INTRO && _intro == Intro::Waiting)
            {
                _intro = Intro::Say;
                _introMs = Tune::kIntroSayMs;
            }
        }

        void KilledUnit(Unit* victim) override
        {
            if (victim && victim->IsPlayer() && InFight() && roll_chance_i(int32(Tune::kKillYellPct)))
                Talk(SAY_KILL, victim);
        }

        // N4: a melee hit that landed. The stack goes on at the next update.
        void DamageDealt(Unit* victim, uint32& damage, DamageEffectType type, SpellSchoolMask mask) override
        {
            McRaidBossAI::DamageDealt(victim, damage, type, mask);
            if (type == DIRECT_DAMAGE && damage && victim && victim->IsPlayer() && InFight())
                _f.wounded.push_back(victim->GetGUID());
        }

        // Nothing kills him under the lava; in the hard mode the blow that would is the rise (D10H).
        void DamageTaken(Unit* attacker, uint32& damage, DamageEffectType type, SpellSchoolMask mask) override
        {
            McRaidBossAI::DamageTaken(attacker, damage, type, mask);
            if (!InFight() || damage < me->GetHealth())
                return;

            if (_f.pose == Pose::Down || (_package && _package->OnFatalBlow(*this, attacker)))
                damage = me->GetHealth() ? me->GetHealth() - 1 : 0;
        }

        void SummonedCreatureDies(Creature* summon, Unit* killer) override
        {
            McRaidBossAI::SummonedCreatureDies(summon, killer);
            if (!summon || !InFight())
                return;

            ObjectGuid const guid = summon->GetGUID();
            if (std::erase_if(_f.sons, [guid](Son const& s) { return s.guid == guid; }))
            {
                ++_f.sonsKilled;
                Log("son-dead", Acore::StringFormat("left={}", _f.sons.size()));
            }
            if (_package)
                _package->OnAddDied(*this, summon, killer);
        }

    protected:
        bool IsHardModePull() const override { return MoltenCoreRework::IsHardModePull(instance); }

        void OnReset() override
        {
            // Never the intro's state: he rises once.
            if (_intro == Intro::Done)
                Surface(false);
            me->SetControlled(true, UNIT_STATE_ROOT);
        }

        void PullTarget(Player* who) override
        {
            if (_intro != Intro::Done)
                FinishIntro(false);
            McRaidBossAI::PullTarget(who);
        }

        void UpdateIdle(uint32 diff) override
        {
            if (_intro != Intro::Say && _intro != Intro::Fight)
                return;

            _introMs = _introMs > diff ? _introMs - diff : 0;
            if (_introMs)
                return;

            if (_intro == Intro::Say)
            {
                Talk(SAY_FIGHT_BEGINS);
                _intro = Intro::Fight;
                _introMs = Tune::kIntroFightMs;
            }
            else
                FinishIntro(true);
        }

        void OnPull(Unit* /*who*/) override
        {
            _f = FightState{};
            ++_serial;
            Mechanic::BeginEncounter(me, { .bossStateId = kSlot });
            _arena.Engage(me);
            Describe();
            Mechanic::HoldTankFacing(me);

            _package.reset();
            if (HardMode())
            {
                _package = CreateSevenRunes(*this);
                if (!_package)
                    LOG_WARN("module.dungeonbosses", "mc ragnaros: a hard mode pull and no seven runes package: the "
                        "plain heroic fight");
            }
            if (_package)
            {
                _package->OnEngage(*this);
                Describe();
            }
        }

        void UpdateFight(uint32 diff) override
        {
            if (!_arena.Update(me, diff))
                return;

            uint32 const serial = _serial;
            uint32 const now = FightMs();
            // A hit may end the fight: nothing goes on after that.
            Land(now);
            if (serial != _serial)
                return;
            UpdateSmash(now);
            if (serial != _serial)
                return;
            UpdateWrath();
            if (serial != _serial)
                return;
            UpdateSplit(now);
            if (serial != _serial)
                return;
            UpdateFlames(now);
            if (serial != _serial)
                return;
            if (now >= _f.wrathDue)
            {
                _f.wrathDue = kNever;
                Wrath();
            }
            UpdateSeeds(now);
            if (serial != _serial)
                return;
            UpdateMeteors(now, diff);
            if (serial != _serial)
                return;
            UpdateSons(diff);
            if (serial != _serial)
                return;
            UpdateTraps(now, diff);
            if (serial != _serial)
                return;
            UpdateAim(now);
            for (Beat const beat : _f.clock.Due(now))
            {
                Fire(beat, now);
                if (serial != _serial)
                    return;
            }
            PlaceBots(now, diff);
            Wounds();
            if (_f.pose == Pose::Up)
            {
                UpdateBlast(now, diff);
                if (serial != _serial)
                    return;
            }
            if (_f.pose != Pose::Down)
            {
                FaceTank(diff);
                if (!me->HasUnitState(UNIT_STATE_CASTING))
                    DoMeleeAttackIfReady();
            }
            if (serial == _serial && _package)
                _package->OnUpdate(*this, diff);
        }

        void OnBeat() override
        {
            if (!_f.sons.empty())
                Describe();
            OfferTrap(false);
        }

        void OnFightEnd(DungeonKit::Raid::FightEnd why) override
        {
            LogSummary(me, kBossKeys[kSlot], Counters());
            for (Meteor& m : _f.meteors)
            {
                m.led.Drop(me);
                m.run->Stop(me);
            }
            for (std::vector<MechanicHandle>* all : { &_f.waves, &_f.wrath, &_f.flames, &_f.falls, &_f.tracked })
                DropAll(*all);
            for (MechanicHandle* one : { &_f.smash, &_f.trapSet, &_f.offer, &_f.handHint, &_f.handDrawn, &_f.split,
                &_f.pile, &_f.seedSet })
                Drop(*one);
            for (HeldPlaces* group : { &_f.melee, &_f.healers, &_f.ranged })
                group->Drop(me);
            RemoveSulfuras();
            Mechanic::ReleaseTankFacing(me);
            _arena.Reset();
            bool const won = why == DungeonKit::Raid::FightEnd::Kill;
            if (!won)
            {
                me->InterruptNonMeleeSpells(false);
                me->RemoveAurasDueToSpell(SPELL_HAMMER_IN_FLOOR);
                if (_f.pose == Pose::Down)
                    Surface(true);
            }
            if (std::unique_ptr<SevenRunesPackage> const package = std::move(_package))
                package->OnEnd(*this, won);
            _f = FightState{};
            ++_serial;
        }

        // The loot, then the brand chest; the frame grants the embers after this and closes the slot last, so the latch
        // is still there for all of them.
        void OnKill(Unit* /*killer*/) override
        {
            me->SetFacingTo(Tune::kDeathFacing);
            AddLoot(BossListRef(kSlot, Heroic()));
            if (HardMode() && _package)
                AddLoot(kListRefHardMode, DungeonKit::Draw::Distinct, std::max<uint32>(1, Held() / kHardModeLootPerK));
            Position const chest(kMajordomoAtRagnaros.x, kMajordomoAtRagnaros.y, kMajordomoAtRagnaros.z,
                kMajordomoAtRagnaros.o);
            OpenBrandChest(*this, &chest);
        }

        std::string PullDetail() const override
        {
            return Acore::StringFormat("wrath={} sons={} runes={}", Targets(Tune::kWrathPer),
                SonCount(Targets(Tune::kSonsPer)), SevenRunesRegistered() ? 1 : 0);
        }

        std::string KillDetail() const override
        {
            return Acore::StringFormat("stage={} traps_left={} supernovas={}", _f.stage, _f.traps.size(), _f.novas);
        }

        void FightAuras(std::vector<uint32>& spells) const override
        {
            spells.insert(spells.end(), { uint32(SPELL_SMASH_MARK), uint32(SPELL_WRATH_MARK),
                uint32(SPELL_BURNING_WOUND), uint32(SPELL_SEED_MARK), uint32(SPELL_METEOR_MARK) });
        }

        std::vector<uint32> MarkAuras() const override
        {
            return { SPELL_SMASH_MARK, SPELL_WRATH_MARK, SPELL_METEOR_MARK };
        }

        bool BrandBusy(uint32 /*brand*/) const override
        {
            uint32 const now = FightMs();
            return _f.pose != Pose::Up || now < _f.busyUntil
                || MoltenCoreKit::InWindows(MoltenCoreKit::kBusySmash, now);
        }

        bool OutOfPlay(Player const* player) const override
        {
            return McRaidBossAI::OutOfPlay(player) || (player && InTheAir(player->GetGUID()));
        }

        // The meteors and the looks never fight.
        bool ZoneSummon(Creature* summon) const override
        {
            return summon && (summon->GetEntry() == NPC_SON_OF_FLAME || summon->GetEntry() == NPC_MOLTEN_ELEMENTAL);
        }

    private:
        // ---- the beats ----------------------------------------------------------------------------------------------

        void Fire(Beat beat, uint32 now)
        {
            if (_f.pose != Pose::Up)
                return;

            switch (beat)
            {
                case Beat::Split:
                    if (!_f.stopped)
                        Split();
                    break;
                case Beat::Smash:
                    Smash();
                    break;
                case Beat::Flames:
                    if (!_f.stopped && FlamesCome(now, _f.stageAt, _f.wallAt))
                        Flames(BandsAtOnce(_f.stage, Heroic()), LongFireFits(now, SeedsGrow()));
                    break;
                case Beat::Trap:
                    if (!_f.stopped)
                        LayTrap();
                    break;
                case Beat::HandHint:
                    HandHint();
                    break;
                case Beat::HandWarn:
                    HandWarn();
                    break;
                case Beat::Hand:
                    HandLands();
                    break;
                case Beat::Wrath:
                {
                    uint32 const at = WrathSlot(now, _f.burnsAt, _f.burning, SeedsGrow());
                    uint32 const next = _f.clock.NextAt(Beat::Wrath);
                    if (at <= now)
                        Wrath();
                    else if (WrathDropped(now, at, next))
                    {
                        ++_f.wrathsDropped;
                        LogCycle("wrath-dropped", Acore::StringFormat("free_in={} next_in={}", at - now, next - now));
                    }
                    else
                    {
                        _f.wrathDue = at;
                        LogCycle("wrath-waits", Acore::StringFormat("ms={} fire_in={}", at - now, _f.burnsAt - now));
                    }
                    break;
                }
                case Beat::SeedsStack:
                    if (SeedsGrow())
                        SeedsStack();
                    break;
                case Beat::Seeds:
                    Seeds();
                    break;
                case Beat::Count:
                    break;
            }
        }

        // ---- small helpers ------------------------------------------------------------------------------------------

        bool SeedsGrow() const { return !_f.stopped && Heroic() && _f.stage >= 3; }

        void Bar(uint32 spell, char const* what)
        {
            SpellCastResult const result = me->CastSpell(me, spell, kBarFlags);
            // The mechanic goes on by the clock: its emote and its shape are there.
            if (result != SPELL_CAST_OK)
                Log(what, Acore::StringFormat("no bar result={}", uint32(result)));
        }

        // Koro's standard: the resolve copies ignore caster modifiers, so the percent grows here.
        float Grown(float pct) const
        {
            return me->HasAura(MoltenCoreKit::SPELL_BRAND_INSPIRE) ? pct * (1.f + Tune::kInspiredPct / 100.f) : pct;
        }

        std::vector<Player*> Raid() const { return MoltenCoreKit::LivingPlayers(me, Tune::kRaidYd); }
        Vec2 Him() const { return DungeonKit::PlaneOf(me); }

        static Vec2 PlaneOf(Position const& at) { return { at.GetPositionX(), at.GetPositionY() }; }
        static Position Of(Point3 const& p) { return Position(p.x, p.y, p.z, p.o); }

        Position OnGround(Vec2 at, float nearZ) const
        {
            float const z = me->GetMapHeight(at.x, at.y, nearZ + 5.f);
            return Position(at.x, at.y, z > INVALID_HEIGHT ? z : nearZ, 0.f);
        }

        void Drop(MechanicHandle& handle)
        {
            if (handle)
                Mechanic::Cancel(me, handle);
            handle = {};
        }

        void DropAll(std::vector<MechanicHandle>& handles)
        {
            for (MechanicHandle const h : handles)
                Mechanic::Cancel(me, h);
            handles.clear();
        }

        void Busy(uint32 ms) { _f.busyUntil = std::max(_f.busyUntil, FightMs() + ms); }

        Creature* Look(Position const& at, uint32 spell, uint32 ms = kLookMs)
        {
            Creature* look = me->SummonCreature(MoltenCoreKit::NPC_KIT_STALKER, at, ms ? TEMPSUMMON_TIMED_DESPAWN
                : TEMPSUMMON_MANUAL_DESPAWN, ms);
            if (look)
            {
                look->SetReactState(REACT_PASSIVE);
                look->CastSpell(look, spell, true);
            }
            return look;
        }

        void Hit(GuidSet const& who, float pct, uint32 spell, uint32 tag)
        {
            if (who.empty())
                return;

            DungeonKit::RegistryHitSpec hit;
            hit.pct = Grown(pct);
            hit.tankPct = hit.pct;
            hit.school = kSchoolFire;
            hit.spellId = spell;
            hit.weakened = false;
            hit.tag = tag;
            DungeonKit::RegistryHit(me, who, hit);
        }

        static GuidSet GuidsOf(std::vector<Player*> const& players)
        {
            GuidSet out;
            for (Player const* p : players)
                out.insert(p->GetGUID());
            return out;
        }

        // The options every warned hit of his shares.
        void Harm(MechanicRef& ref, float pct, uint32 spell, uint32 tag)
        {
            ref.Damage(Grown(pct)).TankDamage(Grown(pct)).School(kSchoolFire).Spell(spell).ZTolerance(Tune::kFloorZYd)
                .Within(FloorBounds(kSlot)).Tag(tag);
        }

        // ---- the throws ---------------------------------------------------------------------------------------------

        bool InTheAir(ObjectGuid who) const
        {
            return std::any_of(_f.flying.begin(), _f.flying.end(), [who](Flying const& f) { return f.who == who; });
        }

        // `yards` straight away from `source`. What they land on is read now, from where they stand: the same answer
        // for a player's client and for a bot.
        void Throw(Player* player, Vec2 source, float yards, float speedZ = Tune::kThrowSpeedZ)
        {
            if (!player || !player->IsAlive() || InTheAir(player->GetGUID()))
                return;

            BossMechanics::ClearBehind::Probe const end = Mechanic::FlightEnd(player,
                Position(source.x, source.y, player->GetPositionZ(), 0.f), BossMechanics::ClearBehind::Throw(yards));
            _f.flying.push_back({ player->GetGUID(), FightMs() + DungeonKit::PushFlightMs(speedZ) + Tune::kThrowSlackMs,
                end.ground == BossMechanics::ClearBehind::Ground::Lava });
            ++_f.throws;
            player->KnockbackFrom(source.x, source.y, DungeonKit::PushSpeedXY(yards, speedZ), speedZ);
        }

        void Land(uint32 now)
        {
            std::vector<std::pair<ObjectGuid, float>> const swept = std::exchange(_f.swept, {});
            for (auto const& [guid, facing] : swept)
                if (Player* p = ObjectAccessor::GetPlayer(*me, guid))
                    Throw(p, DungeonKit::Advance(DungeonKit::PlaneOf(p), facing, -1.f), Tune::kWaveThrowYd);

            GuidSet burned;
            for (Flying const& f : _f.flying)
                if (now >= f.landsAt && f.lava)
                    burned.insert(f.who);
            std::erase_if(_f.flying, [now](Flying const& f) { return now >= f.landsAt; });
            if (burned.empty())
                return;

            _f.lavaLandings += uint32(burned.size());
            Hit(burned, Tune::kLavaPct, SPELL_LAVA_LANDING, TAG_LANDING);
        }

        // H9: his blow throws the meteors and the Sons it reaches as it throws a player.
        template <class Reached>
        void ThrowBodies(Reached const& reached)
        {
            if (!Heroic())
                return;

            float const xy = DungeonKit::PushSpeedXY(Tune::kThrowYd, Tune::kThrowSpeedZ);
            for (Meteor& m : _f.meteors)
            {
                Creature* body = ObjectAccessor::GetCreature(*me, m.body);
                if (!body || m.doomedAt != kNever || Tossed(body) || !reached(body))
                    continue;

                Vec2 const from = DungeonKit::PlaneOf(body);
                std::optional<TrapSpot> const trap = FirstTrapOnFlight(from, Him(), Tune::kThrowYd, TrapSpots(),
                    Tune::kTrapYd);
                body->KnockbackFrom(me->GetPositionX(), me->GetPositionY(), xy, Tune::kThrowSpeedZ);
                ++_f.meteorsThrown;
                if (trap)
                {
                    m.trap = trap->id;
                    m.doomedAt = FightMs() + uint32(float(DungeonKit::PushFlightMs(Tune::kThrowSpeedZ))
                        * std::min(1.f, DungeonKit::Distance(from, trap->at) / Tune::kThrowYd));
                }
                Log("meteor-thrown", Acore::StringFormat("trap={}", trap ? trap->id : 0));
            }
            for (Son const& s : _f.sons)
                if (Creature* son = ObjectAccessor::GetCreature(*me, s.guid))
                    if (son->IsAlive() && !Tossed(son) && reached(son))
                        son->KnockbackFrom(me->GetPositionX(), me->GetPositionY(), xy, Tune::kThrowSpeedZ);
        }

        // ---- N1: Sulfuras Smash, its waves and the hammer in the floor ----------------------------------------------

        void Smash()
        {
            Player* on = PickOne(false);
            if (!on)
                return;

            Drop(_f.smash);
            _f.smashOn = on->GetGUID();
            _f.smashAt = on->GetPosition();
            _f.smashLocksAt = FightMs() + Tune::kSmashFollowMs;
            _f.smashLandsAt = kNever;
            Busy(Tune::kSmashFollowMs + Tune::kSmashLockMs);
            Bar(SPELL_SMASH_BAR, "smash");
            Talk(EMOTE_SMASH, on);
            me->AddAura(SPELL_SMASH_MARK, on);
            DungeonKit::ImpactSpec drawn;               // telegraph only: the circle that stays is the hit
            drawn.pct = 0.f;
            drawn.weakened = false;
            drawn.tag = TAG_SMASH;
            _f.smash = DungeonKit::FollowThenLand(me, on, Tune::kSmashYd, Ms(Tune::kSmashFollowMs), drawn)
                .DropSpot(BossMechanics::DropSpotRule().Within(FloorBounds(kSlot)).Away())
                .Color(BossMechanics::Color::Red).Handle();
            ++_f.smashes;
            LogCycle("smash", Acore::StringFormat("on={}", on->GetName()));
        }

        void UpdateSmash(uint32 now)
        {
            if (_f.smashLocksAt != kNever)
            {
                // Where the marked player stands, or last stood.
                Player* on = ObjectAccessor::GetPlayer(*me, _f.smashOn);
                if (on && on->IsAlive() && !InTheAir(_f.smashOn))
                    _f.smashAt = on->GetPosition();
                if (now >= _f.smashLocksAt)
                {
                    _f.smashLocksAt = kNever;
                    LockSmash(now);
                }
            }
            if (now >= _f.smashLandsAt)
            {
                _f.smashLandsAt = kNever;
                SmashLands(now);
            }
        }

        void LockSmash(uint32 now)
        {
            Drop(_f.smash);
            _f.smashAt = OnGround(PlaneOf(_f.smashAt), _f.smashAt.GetPositionZ());
            _f.smashLandsAt = now + Tune::kSmashLockMs;
            {
                MechanicRef ref = Mechanic::Circle(me, Anchor(_f.smashAt), Tune::kSmashYd, Ms(Tune::kSmashLockMs));
                Harm(ref, Tune::kSmashPct(Heroic()), SPELL_SMASH_HIT, TAG_SMASH);
                ref.Color(BossMechanics::Color::Red);
                _f.smash = ref.Handle();
            }

            uint32 const serial = _serial;
            _f.waves.clear();
            for (float const facing : WaveFacings(Him(), PlaneOf(_f.smashAt)))
            {
                BossMechanics::LineFrontSpec wave;
                wave.facing = facing;
                wave.travelYd = Tune::kWaveTravelYd;
                wave.widthYd = Tune::kWaveWidthYd;
                wave.bandYd = Tune::kWaveBandYd;
                wave.speed = Tune::kWaveSpeed;
                // Off the wall's end: it changes nothing of the wall, and says that it is dodged beside it (a wall
                // with no gap logs a warning each time).
                wave.gaps.push_back({ Tune::kWaveWidthYd, 1.f });
                Position const start = OnGround(DungeonKit::Advance(PlaneOf(_f.smashAt), facing, Tune::kWaveFromYd),
                    _f.smashAt.GetPositionZ());
                MechanicRef ref = Mechanic::LineFront(me, start, wave, Ms(Tune::kSmashLockMs));
                Harm(ref, Tune::kWavePct, SPELL_WAVE_HIT, TAG_WAVE);
                ref.Color(BossMechanics::Color::Orange).OnHit([this, serial, facing](Unit* hit)
                {
                    if (serial != _serial || !hit || !hit->IsPlayer())
                        return;

                    ++_f.waveHits;
                    _f.swept.emplace_back(hit->GetGUID(), facing);
                });
                _f.waves.push_back(ref.Handle());
            }
        }

        void SmashLands(uint32 now)
        {
            _f.smash = {};
            _f.hammerAt = _f.smashAt;
            _f.hammerUntil = now + Tune::kHammerMs;
            _f.wavesUntil = now + uint32(Tune::kWaveTravelYd / Tune::kWaveSpeed * 1000.f);
            Look(_f.smashAt, SPELL_SMASH_LOOK);
            Look(_f.smashAt, SPELL_HAMMER_GLOW, Tune::kHammerMs);
            me->AddAura(SPELL_HAMMER_IN_FLOOR, me);
            uint32 const rolls = uint32(Tune::kWaveTravelYd / Tune::kWaveSpeed * 1000.f);
            for (float const facing : WaveFacings(Him(), PlaneOf(_f.smashAt)))
            {
                Vec2 const from = DungeonKit::Advance(PlaneOf(_f.smashAt), facing, Tune::kWaveFromYd);
                Creature* embers = Look(OnGround(from, _f.smashAt.GetPositionZ()), SPELL_WAVE_LOOK, rolls);
                if (!embers)
                    continue;

                Position const to = OnGround(DungeonKit::Advance(from, facing, Tune::kWaveTravelYd),
                    _f.smashAt.GetPositionZ());
                embers->SetSpeed(MOVE_RUN, Tune::kWaveSpeed / 7.f);
                embers->GetMotionMaster()->MovePoint(0, to, FORCED_MOVEMENT_NONE, 0.f, false);
            }
            Log("hammer", Acore::StringFormat("at=({:.0f}, {:.0f}) yards={:.0f}", _f.smashAt.GetPositionX(),
                _f.smashAt.GetPositionY(), me->GetExactDist2d(&_f.smashAt)));
            if (_package)
                _package->OnSmashLanded(*this, { _f.hammerAt, Tune::kSmashYd, Tune::kHammerMs });
        }

        // ---- N2: Magma Traps ----------------------------------------------------------------------------------------

        std::vector<TrapSpot> TrapSpots() const
        {
            uint32 const now = FightMs();
            std::vector<TrapSpot> out;
            for (Trap const& t : _f.traps)
                if (now >= t.armsAt)
                    out.push_back({ t.id, PlaneOf(t.at) });
            return out;
        }

        uint32 HazardAdd(Position const& at, uint32 warnMs)
        {
            // No damage of its own: the ring and what the bots walk round.
            if (!_f.trapSet)
                _f.trapSet = Mechanic::ZoneSet(me, BossMechanics::ZoneSets::Spec().ZTolerance(kTrapZYd))
                    .Color(BossMechanics::Color::Orange).Tag(TAG_TRAP).Handle();
            return Mechanic::ZoneSetAdd(me, _f.trapSet, at, Tune::kTrapYd, Ms(warnMs));
        }

        void LayTrap()
        {
            std::vector<std::pair<Player*, Position>> const picked = PickDry(1, false);
            if (picked.empty())
            {
                LogCycle("trap", "none: nobody near dry floor");
                return;
            }

            Player const* on = picked.front().first;
            Trap trap;
            trap.id = ++_f.trapIds;
            trap.at = picked.front().second;
            trap.armsAt = FightMs() + Tune::kTrapWarnMs;
            trap.circle = HazardAdd(trap.at, Tune::kTrapWarnMs);
            if (Creature* look = Look(trap.at, SPELL_TRAP_LOOK, 0))
                trap.look = look->GetGUID();
            _f.traps.push_back(trap);
            ++_f.trapsLaid;
            Busy(Tune::kTrapWarnMs);
            LogCycle("trap", Acore::StringFormat("id={} on={} armed={}", trap.id, on->GetName(), _f.traps.size()));
        }

        void RemoveTrap(uint32 id, bool burst)
        {
            auto const it = std::find_if(_f.traps.begin(), _f.traps.end(), [id](Trap const& t) { return t.id == id; });
            if (it == _f.traps.end())
                return;

            if (_f.offered == id)
            {
                Drop(_f.offer);
                _f.offered = 0;
            }
            if (it->circle)
                Mechanic::ZoneSetRemove(me, _f.trapSet, it->circle);
            if (Creature* look = ObjectAccessor::GetCreature(*me, it->look))
                look->DespawnOrUnsummon();
            Position const at = it->at;
            _f.traps.erase(it);
            if (burst)
                Look(at, SPELL_TRAP_BURST);
        }

        void UpdateTraps(uint32 now, uint32 diff)
        {
            if (_f.offered && (now >= _f.offerEnds || !OffTankFit(_f.offeredTo)))
                Withdraw();
            _f.trapPollMs += diff;
            if (_f.trapPollMs < Tune::kTrapPollMs || _f.traps.empty())
                return;

            _f.trapPollMs = 0;
            std::vector<std::pair<Trap, ObjectGuid>> tripped;
            for (Player* p : Raid())
            {
                if (InTheAir(p->GetGUID()))
                    continue;

                for (Trap const& t : _f.traps)
                    if (now >= t.armsAt && p->GetExactDist2d(&t.at) <= Tune::kTrapYd
                        && std::fabs(p->GetPositionZ() - t.at.GetPositionZ()) <= kTrapZYd
                        && std::none_of(tripped.begin(), tripped.end(),
                            [&t](std::pair<Trap, ObjectGuid> const& o) { return o.first.id == t.id; }))
                    {
                        tripped.emplace_back(t, p->GetGUID());
                        break;
                    }
            }
            if (tripped.empty())
                return;

            for (auto const& [trap, guid] : tripped)
            {
                bool const cleared = trap.id == _f.offered && guid == _f.offeredTo;
                _f.trapsCleared += cleared ? 1 : 0;
                RemoveTrap(trap.id, true);
                Player* p = ObjectAccessor::GetPlayer(*me, guid);
                Log("trap-off", Acore::StringFormat("id={} by={} cleared={} armed={}", trap.id,
                    p ? p->GetName() : std::string("-"), cleared ? 1 : 0, _f.traps.size()));
                Throw(p, PlaneOf(trap.at), Tune::kTrapLaunchYd, Tune::kTrapLaunchSpeedZ);
            }
            _f.trapsTripped += uint32(tripped.size());
            _f.lastTrapAt = now;
            Hit(GuidsOf(Raid()), Tune::kTrapPct * float(tripped.size()), SPELL_TRAP_HIT, TAG_TRAP);
        }

        // Alive, on the ground, and not holding him.
        bool OffTankFit(ObjectGuid guid) const
        {
            Player const* p = ObjectAccessor::GetPlayer(*me, guid);
            return p && p->IsAlive() && p != me->GetVictim();
        }

        Player* OffTank() const
        {
            Player* best = nullptr;
            for (Player* p : Raid())
                if (p != me->GetVictim() && p->HasTankSpec() && !InTheAir(p->GetGUID())
                    && (!best || p->GetHealthPct() > best->GetHealthPct()))
                    best = p;
            return best;
        }

        void OfferTrap(bool force)
        {
            if (_f.offered || _f.traps.empty() || _f.pose != Pose::Up)
                return;

            uint32 const now = FightMs();
            Player* off = OffTank();
            if (!off)
                return;

            ClearView view;
            view.offTankReady = force || off->GetHealthPct() >= Tune::kTrapClearHealthPct;
            view.raidBusy = !force && (_f.smashLocksAt != kNever || _f.smashLandsAt != kNever || _f.burnsAt != kNever
                || _f.seedsAt != kNever || now < _f.wrathUntil || _f.wrathDue != kNever
                || _f.clock.NextAt(Beat::Smash) < now + kTrapBusyMs
                || _f.clock.NextAt(Beat::Split) < now + kTrapBusyMs);
            view.sinceLastMs = _f.lastTrapAt ? now - _f.lastTrapAt : kNever;
            view.meteors = force ? 0 : uint32(_f.meteors.size());
            std::optional<TrapSpot> const pick = TrapToClear(view, DungeonKit::PlaneOf(off), TrapSpots());
            if (!pick)
                return;

            auto const trap = std::find_if(_f.traps.begin(), _f.traps.end(), [&pick](Trap const& t)
            {
                return t.id == pick->id;
            });
            if (trap == _f.traps.end())
                return;

            // Out of the hazard set, or the bots' off tank would never step on it; the Soak keeps the others off.
            if (trap->circle)
                Mechanic::ZoneSetRemove(me, _f.trapSet, trap->circle);
            trap->circle = 0;
            _f.offered = trap->id;
            _f.offeredTo = off->GetGUID();
            _f.offerEnds = now + Tune::kTrapClearMs;
            BossMechanics::Eligibility who;
            who.carriers.insert(off->GetGUID());
            who.playersOnly = true;
            _f.offer = Mechanic::Soak(me, Anchor(trap->at), Tune::kTrapYd, 1, Ms(Tune::kTrapClearMs)).Eligible(who)
                .KeepOutIneligible().MissedSoak(BossMechanics::MissedSoakMode::Never).MustMeet()
                .Within(FloorBounds(kSlot)).Tag(TAG_TRAP_CLEAR).Handle();
            Log("trap-offer", Acore::StringFormat("id={} to={}", trap->id, off->GetName()));
        }

        void Withdraw()
        {
            uint32 const id = std::exchange(_f.offered, 0);
            Drop(_f.offer);
            for (Trap& t : _f.traps)
                if (t.id == id && !t.circle)
                    t.circle = HazardAdd(t.at, 0);
        }

        // ---- N3: Wrath and Hand -------------------------------------------------------------------------------------

        Player* PickOne(bool nonTank)
        {
            std::vector<Player*> const one = Pick(1, nonTank);
            return one.empty() ? nullptr : one.front();
        }

        std::vector<Player*> Pick(uint32 count, bool nonTank, GuidSet const& without = {})
        {
            DungeonKit::PickRule rule = RandomPlayerRule(me, kSlot, nonTank);
            for (Flying const& f : _f.flying)
                rule.exclude.push_back(f.who.GetRawValue());
            DungeonKit::ExcludeGuids(rule, without);
            return DungeonKit::PickPlayers(me, rule, count);
        }

        // As Pick, each with the dry floor next to them. Whoever floats over open lava with none in reach is passed
        // over: what falls there would lie in the lava.
        std::vector<std::pair<Player*, Position>> PickDry(uint32 count, bool nonTank)
        {
            std::vector<std::pair<Player*, Position>> out;
            for (Player* p : Pick(count + Tune::kDrySpare, nonTank))
            {
                if (out.size() >= count)
                    break;
                if (std::optional<Position> const dry = Mechanic::DryFloorNear(me, p->GetPosition()))
                    out.emplace_back(p, *dry);
            }
            return out;
        }

        // H9 (section 7 #29 A): the place from which one of `picks` throws a meteor onto a trap, and who is nearest.
        struct Aim
        {
            ObjectGuid carrier;
            ObjectGuid meteor;
            Position at;
        };

        std::optional<Aim> LineUp(std::vector<Player*> const& picks) const
        {
            std::vector<TrapSpot> const traps = TrapSpots();
            if (!Heroic() || traps.empty())
                return std::nullopt;

            std::optional<Aim> best;
            float bestYd = 0.f;
            for (Meteor const& m : _f.meteors)
            {
                Creature* body = ObjectAccessor::GetCreature(*me, m.body);
                if (!body || m.doomedAt != kNever || Tossed(body))
                    continue;

                Vec2 const at = DungeonKit::PlaneOf(body);
                std::optional<Vec2> const prey = PreyAt(me, *m.run);
                if (!MayAim(at, prey))
                    continue;

                for (Player* p : picks)
                {
                    std::optional<Vec2> const spot = AimSpot(Him(), at, prey, DungeonKit::PlaneOf(p),
                        Tune::kWrathMs, traps);
                    if (!spot)
                        break;

                    float const yd = DungeonKit::Distance(*spot, DungeonKit::PlaneOf(p));
                    if ((best && yd >= bestYd) || !AimFitsFor(p, *spot))
                        continue;

                    best = Aim{ p->GetGUID(), m.body, OnGround(*spot, body->GetPositionZ()) };
                    bestYd = yd;
                }
            }
            return best;
        }

        // Is that place fit for him to throw from (AimUsable)?
        bool AimFitsFor(Player* p, Vec2 spot) const
        {
            std::vector<TrapSpot> traps;
            for (Trap const& t : _f.traps)
                traps.push_back({ t.id, PlaneOf(t.at) });
            bool const hunted = std::any_of(_f.meteors.begin(), _f.meteors.end(), [p](Meteor const& m)
            {
                return m.run->Active() && m.run->Target() == p->GetGUID();
            });
            return AimFits(p, spot, hunted, Raid(), traps);
        }

        // Ruling R3: the place goes with the meteor.
        void UpdateAim(uint32 now)
        {
            if (!_f.aim.Active())
                return;

            auto const m = std::find_if(_f.meteors.begin(), _f.meteors.end(), [this](Meteor const& o)
            {
                return o.body == _f.aim.Meteor();
            });
            Creature* const body = m != _f.meteors.end() && m->doomedAt == kNever
                ? ObjectAccessor::GetCreature(*me, m->body) : nullptr;
            if (now >= _f.wrathUntil || !body || Tossed(body))
            {
                _f.aim.End();
                return;
            }
            Player* const carrier = ObjectAccessor::GetPlayer(*me, _f.aim.Carrier());
            if (_f.aim.Update(me, now, body, PreyAt(me, *m->run), TrapSpots(), FloorBounds(kSlot),
                [this, carrier](Vec2 spot) { return carrier && AimFitsFor(carrier, spot); }))
                ++_f.aimedAgain;
        }

        void Wrath()
        {
            std::vector<Player*> const picks = Pick(Targets(Tune::kWrathPer), true);
            if (picks.empty())
                return;

            std::optional<Aim> const aimed = LineUp(picks);
            uint32 const serial = _serial;
            _f.wrath.clear();
            _f.wrathOn.clear();
            _f.aim.End();
            for (Player* p : picks)
            {
                _f.wrathOn.insert(p->GetGUID());
                DungeonKit::ImpactSpec impact;
                impact.pct = Grown(Tune::kWrathPct);
                impact.tankPct = impact.pct;
                impact.school = kSchoolFire;
                impact.spellId = SPELL_WRATH_HIT;
                impact.weakened = false;
                impact.tag = TAG_WRATH;
                ObjectGuid const carrier = p->GetGUID();
                MechanicRef ref = DungeonKit::FollowThenLand(me, p, Tune::kWrathYd, Ms(Tune::kWrathMs), impact,
                    [this, serial, carrier](Creature* /*owner*/, Position const& spot,
                        BossMechanics::ResolveResult const& r)
                    {
                        if (serial == _serial)
                            _f.landed.push_back({ carrier, spot, r.hits });
                    });
                ref.ZTolerance(Tune::kFloorZYd).Within(FloorBounds(kSlot)).Color(BossMechanics::Color::Purple);
                if (aimed && aimed->carrier == carrier)
                {
                    ref.DropSpot(AimedThrow::Rule(ref.Id(), aimed->at, FloorBounds(kSlot)));
                    _f.aim.Begin(ref.Id(), carrier, aimed->meteor, PlaneOf(aimed->at), FightMs());
                }
                else
                    ref.ClearBehind(BossMechanics::ClearBehind::Throw(Tune::kThrowYd));
                _f.wrath.push_back(ref.Handle());
                me->AddAura(SPELL_WRATH_MARK, p);
            }
            _f.linedUp += aimed ? 1 : 0;
            _f.wrathUntil = FightMs() + Tune::kWrathMs;
            if (roll_chance_i(int32(Tune::kWrathYellPct)))
                Talk(SAY_WRATH);
            LogCycle("wrath", Acore::StringFormat("marked={} aimed={} armed={}", picks.size(), aimed ? 1 : 0,
                _f.traps.size()));
        }

        void UpdateWrath()
        {
            if (_f.landed.empty())
                return;

            std::vector<WrathLanding> const landed = std::exchange(_f.landed, {});
            GuidSet carriers;
            GuidSet thrown;
            for (WrathLanding const& l : landed)
            {
                Look(l.at, SPELL_WRATH_LOOK);
                Player* carrier = ObjectAccessor::GetPlayer(*me, l.carrier);
                if (carrier && carrier->IsAlive() && !InTheAir(l.carrier))
                {
                    carriers.insert(l.carrier);
                    thrown.insert(l.carrier);
                }
                for (ObjectGuid const& guid : l.hits)
                    if (guid.IsPlayer())
                        thrown.insert(guid);
            }
            // A circle never hits the one who carries it.
            uint32 const serial = _serial;
            Hit(carriers, Tune::kWrathPct, SPELL_WRATH_HIT, TAG_WRATH);
            if (serial != _serial)
                return;

            for (ObjectGuid const& guid : thrown)
                Throw(ObjectAccessor::GetPlayer(*me, guid), Him(), Tune::kThrowYd);
            ThrowBodies([&landed](Creature const* body)
            {
                return std::any_of(landed.begin(), landed.end(), [body](WrathLanding const& l)
                {
                    return body->GetExactDist2d(&l.at) <= Tune::kWrathYd;
                });
            });
            Log("wrath-lands", Acore::StringFormat("circles={} thrown={}", landed.size(), thrown.size()));
        }

        void HandHint()
        {
            _f.handUntil = FightMs() + Tune::kHandHintMs + DungeonKit::PushFlightMs(Tune::kThrowSpeedZ)
                + Tune::kThrowSlackMs;
            // Nothing is drawn and nobody is hit: the bots alone read it (section 10 #27 A).
            _f.handHint = Mechanic::Circle(me, Anchor(me), Tune::kHandYd, Ms(Tune::kHandHintMs)).NoTelegraph()
                .ClearBehind(BossMechanics::ClearBehind::Throw(Tune::kThrowYd)).ZTolerance(Tune::kFloorZYd)
                .Within(FloorBounds(kSlot)).Tag(TAG_HAND).Handle();
        }

        void HandWarn()
        {
            _f.handWarned = true;
            Busy(Tune::kHandWarnMs);
            Talk(SAY_HAND);
            _f.handDrawn = Mechanic::Circle(me, Anchor(me), Tune::kHandYd, Ms(Tune::kHandWarnMs)).Decoy()
                .Color(BossMechanics::Color::Red).Tag(TAG_HAND).Handle();
        }

        void HandLands()
        {
            if (!std::exchange(_f.handWarned, false))
                return;

            _f.handHint = {};
            _f.handDrawn = {};
            me->CastSpell(me, SPELL_HAND_LOOK, true);
            std::vector<Player*> near = MoltenCoreKit::LivingPlayers(me, Tune::kHandYd);
            std::erase_if(near, [this](Player const* p) { return InTheAir(p->GetGUID()); });
            GuidSet const who = GuidsOf(near);
            uint32 const serial = _serial;
            Hit(who, Tune::kHandPct, SPELL_HAND_HIT, TAG_HAND);
            if (serial != _serial)
                return;

            for (ObjectGuid const& guid : who)
                Throw(ObjectAccessor::GetPlayer(*me, guid), Him(), Tune::kThrowYd);
            ThrowBodies([this](Creature const* body) { return body->GetExactDist2d(me) <= Tune::kHandYd; });
            LogCycle("hand", Acore::StringFormat("thrown={}", who.size()));
        }

        // ---- N4 -----------------------------------------------------------------------------------------------------

        void Wounds()
        {
            std::vector<ObjectGuid> const wounded = std::exchange(_f.wounded, {});
            for (ObjectGuid const& guid : wounded)
                if (Player* p = ObjectAccessor::GetPlayer(*me, guid); p && p->IsAlive())
                    DungeonKit::AddStacks(p, SPELL_BURNING_WOUND, 1, me);
        }

        // ---- N5: Splitting Blow, the Sons and the hammer ------------------------------------------------------------

        void Split()
        {
            if (_f.pose != Pose::Up)
                return;

            // What he had begun does not land from under the lava.
            Drop(_f.smash);
            DropAll(_f.waves);
            _f.smashLocksAt = kNever;
            _f.smashLandsAt = kNever;
            Drop(_f.handHint);
            Drop(_f.handDrawn);
            _f.handWarned = false;
            _f.wrathDue = kNever;           // WrathSlot leaves none for this second
            Drop(_f.pile);
            _f.seedsCalled = false;
            Withdraw();

            _f.pose = Pose::Raising;
            _f.lastSpot = int(PickSplitSpot(_f.lastSpot, urand(0, 1000)));
            _f.buried = OnGround(kSplitSpots[_f.lastSpot].XY(), kSplitSpots[_f.lastSpot].z);
            _f.splitLandsAt = FightMs() + Tune::kSplitRaiseMs;
            Bar(SPELL_SPLIT_BAR, "split");
            Talk(EMOTE_SPLIT);
            Talk(SplitYell(_f.splits));
            ++_f.splits;
            MechanicRef ref = Mechanic::Circle(me, Anchor(_f.buried), Tune::kSplitYd, Ms(Tune::kSplitRaiseMs));
            Harm(ref, Tune::kSplitPct, SPELL_SPLIT_HIT, TAG_SPLIT);
            ref.Color(BossMechanics::Color::Red);
            _f.split = ref.Handle();
            LogCycle("split", Acore::StringFormat("n={} spot={}", _f.splits, _f.lastSpot));
        }

        void UpdateSplit(uint32 now)
        {
            if (now >= _f.splitLandsAt)
            {
                _f.splitLandsAt = kNever;
                _f.split = {};
                Submerge(now);
            }
            else if (_f.pose == Pose::Down && (_f.sons.empty() || now >= _f.emergesAt))
                Emerge(now);
        }

        void Submerge(uint32 now)
        {
            _f.pose = Pose::Down;
            _f.emergesAt = now + Tune::kSubmergedMs;
            // The threat stays (the design drops the stock wipe).
            me->SetReactState(REACT_PASSIVE);
            me->InterruptNonMeleeSpells(false);
            me->AttackStop();
            me->SetUnitFlag(UNIT_FLAG_NOT_SELECTABLE | UNIT_FLAG_NON_ATTACKABLE);
            me->SetEmoteState(EMOTE_STATE_SUBMERGED);
            me->CastSpell(me, SPELL_STOCK_SUBMERGE_VISUAL, true);
            Look(_f.buried, SPELL_SMASH_LOOK);
            RemoveSulfuras();
            if (GameObject* go = me->SummonGameObject(GO_BURIED_SULFURAS, _f.buried.GetPositionX(),
                _f.buried.GetPositionY(), _f.buried.GetPositionZ(), 0.f, 0.f, 0.f, 0.f, 0.f, 0))
                _f.sulfuras = go->GetGUID();

            uint32 const count = SonCount(Targets(Tune::kSonsPer));
            uint32 const health = Tune::kSonHealth(Heroic());
            for (Point3 const& at : SonSpots(PlaneOf(_f.buried), count))
            {
                Creature* son = me->SummonCreature(NPC_SON_OF_FLAME, MoltenCoreKit::DrySpot(me,
                    OnGround(at.XY(), at.z)), TEMPSUMMON_CORPSE_TIMED_DESPAWN, kLookMs);
                if (!son)
                    continue;

                ApplyAddHealth(son, health);
                son->CastSpell(son, SPELL_SONS_RISE, true);
                _f.sons.push_back({ son->GetGUID() });
            }
            Describe();
            LogCycle("submerge", Acore::StringFormat("sons={} of {}", _f.sons.size(), count));
        }

        // The look and the flags of a Ragnaros above the lava.
        void Surface(bool rising)
        {
            me->RemoveUnitFlag(UNIT_FLAG_NOT_SELECTABLE | UNIT_FLAG_NON_ATTACKABLE);
            me->SetImmuneToAll(false);
            me->SetReactState(REACT_AGGRESSIVE);
            me->ClearEmoteState();
            me->RemoveAurasDueToSpell(SPELL_STOCK_SUBMERGE_VISUAL);
            if (rising)
                me->HandleEmoteCommand(EMOTE_ONESHOT_EMERGE);
        }

        void Emerge(uint32 now)
        {
            uint32 const left = uint32(_f.sons.size());
            _f.pose = Pose::Up;
            _f.emergesAt = kNever;
            Surface(true);
            _f.stage = std::min<uint32>(_f.stage + 1, 3);
            _f.stageAt = now;
            if (_f.stage >= 3 && _f.wallAt == kNever)
                _f.wallAt = now + Tune::kWallAfterMs;
            LogCycle("emerge", Acore::StringFormat("stage={} sons_left={} supernovas={}", _f.stage, left, _f.novas));
            _f.meteorsDue = Heroic();
            // The Sons still on their way go on: Sulfuras stays until the last one is dead or there.
            Describe();
        }

        void RemoveSulfuras()
        {
            if (GameObject* go = ObjectAccessor::GetGameObject(*me, _f.sulfuras))
                go->Delete();
            _f.sulfuras.Clear();
        }

        void DropSons()
        {
            _f.sons.clear();
            _f.groupSons.clear();
            summons.DespawnEntry(NPC_SON_OF_FLAME);
            RemoveSulfuras();
        }

        static float SonSpeedNow(Creature const* son)
        {
            return SonSpeed(son->GetHealthPct(),
                -float(son->GetMaxNegativeAuraModifier(SPELL_AURA_MOD_DECREASE_SPEED)));
        }

        // Every update: a Son on its way never runs at the engine's speed because a slow landed or faded.
        void KeepSonSpeed(Son& s)
        {
            Creature* son = s.speed > 0.f ? ObjectAccessor::GetCreature(*me, s.guid) : nullptr;
            if (!son || !son->IsAlive() || Tossed(son)
                || son->HasUnitState(UNIT_STATE_NOT_MOVE | UNIT_STATE_LOST_CONTROL))
                return;

            float const wants = SonSpeedNow(son);
            if (wants <= 0.f || !SonSpeedOff(son->GetSpeed(MOVE_RUN), wants))
                return;

            s.speed = wants;
            son->SetSpeed(MOVE_RUN, wants / 7.f);       // the walk goes on at it
        }

        void UpdateSons(uint32 diff)
        {
            if (_f.sons.empty())
            {
                if (_f.sulfuras && _f.pose == Pose::Up)
                    RemoveSulfuras();
                return;
            }

            for (Son& s : _f.sons)
                KeepSonSpeed(s);
            _f.sonMs += diff;
            if (_f.sonMs < kSonPollMs)
                return;

            uint32 const elapsed = std::exchange(_f.sonMs, 0);
            std::vector<ObjectGuid> there;
            std::vector<ObjectGuid> gone;
            for (Son& s : _f.sons)
            {
                Creature* son = ObjectAccessor::GetCreature(*me, s.guid);
                if (!son || !son->IsAlive())
                {
                    gone.push_back(s.guid);
                    continue;
                }
                if (Tossed(son) || son->HasUnitState(UNIT_STATE_NOT_MOVE | UNIT_STATE_LOST_CONTROL))
                {
                    s.speed = 0.f;                      // held or thrown: it is sent on at the first free step
                    continue;
                }
                if (son->GetExactDist2d(&_f.buried) <= Tune::kSonReachYd)
                {
                    there.push_back(s.guid);
                    continue;
                }

                float const speed = SonSpeedNow(son);
                s.aimMs += elapsed;
                if (speed == s.speed && s.aimMs < Tune::kSonAimMs)
                    continue;

                s.aimMs = 0;
                s.speed = speed;
                if (speed <= 0.f)
                {
                    son->StopMoving();
                    continue;
                }
                son->SetSpeed(MOVE_RUN, speed / 7.f);
                son->GetMotionMaster()->MovePoint(kSonPoint, _f.buried);
            }
            std::erase_if(_f.sons, [&](Son const& s)
            {
                return std::find(there.begin(), there.end(), s.guid) != there.end()
                    || std::find(gone.begin(), gone.end(), s.guid) != gone.end();
            });
            if (there.empty())
                return;

            for (ObjectGuid const& guid : there)
                if (Creature* son = ObjectAccessor::GetCreature(*me, guid))
                    son->DespawnOrUnsummon();
            Look(_f.buried, SPELL_SUPERNOVA_LOOK);
            _f.novas += uint32(there.size());
            LogCycle("supernova", Acore::StringFormat("sons={} left={}", there.size(), _f.sons.size()));
            // One hit a Son: two at once are survivable only if the raid is ready for it.
            uint32 const serial = _serial;
            for (std::size_t i = 0; i < there.size() && serial == _serial; ++i)
                Hit(GuidsOf(Raid()), Tune::kSupernovaPct(Heroic()), SPELL_SUPERNOVA_HIT, TAG_SPLIT);
        }

        // ---- N6: Engulfing Flames -----------------------------------------------------------------------------------

        void DropFlames()
        {
            DropAll(_f.flames);
            _f.burning = 0;
            _f.burnsAt = kNever;
            _f.wallAt = kNever;
        }

        void Flames(uint32 atOnce, bool longFits)
        {
            uint32 const mask = PickBands(atOnce, _f.lastBands, urand(0, 1000), longFits);
            if (!mask || _f.burnsAt != kNever)
                return;

            uint32 const warn = FlamesWarnMs(mask);
            _f.lastBands = mask;
            _f.burning = mask;
            _f.burnsAt = FightMs() + warn;
            Busy(warn);
            Talk(EMOTE_FLAMES);
            Position const at = me->GetPosition();
            _f.flames.clear();
            uint32 const serial = _serial;
            auto const shape = [this, &at, warn](Band const& band)
            {
                return band.inner > 0.f ? Mechanic::Donut(me, Anchor(at), band.inner, band.outer, Ms(warn))
                    : Mechanic::Circle(me, Anchor(at), band.outer, Ms(warn));
            };
            // Drawn band by band, harmless and unseen by the bots; what hits, and what they read, is not drawn.
            for (std::size_t i = 0; i < kBands.size(); ++i)
                if (mask & (1u << i))
                {
                    MechanicRef drawn = shape(kBands[i]);
                    drawn.Decoy().Color(BossMechanics::Color::Orange).ZTolerance(Tune::kFloorZYd).Tag(TAG_FLAMES);
                    _f.flames.push_back(drawn.Handle());
                }
            for (Band const& band : FlameShapes(mask))
            {
                MechanicRef ref = shape(band);
                Harm(ref, Tune::kFlamesPct, SPELL_FLAMES_HIT, TAG_FLAMES);
                ref.NoTelegraph().OnHit([this, serial](Unit* hit)
                {
                    if (serial == _serial && hit && hit->IsPlayer())
                        ++_f.flameHits;
                });
                _f.flames.push_back(ref.Handle());
            }
            LogCycle("flames", Acore::StringFormat("near={} middle={} far={} warn={}", mask & kBandNear ? 1 : 0,
                mask & kBandMiddle ? 1 : 0, mask & kBandFar ? 1 : 0, warn));
        }

        void BurnLooks(uint32 mask)
        {
            for (std::size_t i = 0; i < kBands.size(); ++i)
                if (mask & (1u << i))
                    me->CastSpell(me, SpellOfBand(i), true);
        }

        void UpdateFlames(uint32 now)
        {
            if (now >= _f.burnsAt)
            {
                BurnLooks(_f.burning);
                if (_f.burning & kBandNear)
                    _f.nearBurnedAt = now;
                _f.burnsAt = kNever;
                _f.burning = 0;
                _f.flames.clear();
            }
            if (now < _f.wallAt)
                return;

            // The wall: nowhere to stand, so nothing is drawn.
            _f.wallAt = now + Tune::kWallEveryMs;
            if (!_f.walls++)
                Talk(EMOTE_FLAMES);
            BurnLooks(kBandAll);
            LogCycle("wall", Acore::StringFormat("n={}", _f.walls));
            Hit(GuidsOf(Raid()), Tune::kFlamesPct, SPELL_FLAMES_HIT, TAG_FLAMES);
        }

        // Ruling R2 and after it: from stage 2 on the bots have places, the melee at the ledge's mouth, the ranged and
        // the healers outside where a throw ends dry. In stage 1 the raid stands where it came in, at Majordomo's pool:
        // the way from there out to that ground leads round through the mouth, away from the tanks. A place is a hard
        // one to a bot, so it is theirs only while nothing else moves them: no Smash or wave, no fire over the place,
        // no seeds, no falling meteor, no Son or elemental to kill, for the melee no blow of the Hand; no circle of the
        // Wrath, meteor or brand of their own, outside no circle of another's beside them either. The healers stand
        // at the mouth only while his victim is in reach from there.
        void PlaceBots(uint32 now, uint32 diff)
        {
            // The healers first: they are the nearest to the mouth.
            for (HeldPlaces* group : { &_f.melee, &_f.healers, &_f.ranged })
                if (group->Look(diff))
                    PlaceGroup(*group, now);
        }

        void PlaceGroup(HeldPlaces& group, uint32 now)
        {
            bool const melee = &group == &_f.melee;
            HeldPlaces::Scene scene;
            scene.allowed = _f.stage >= 2 && !_f.stopped && _f.pose == Pose::Up && _f.sons.empty()
                && _f.smashLocksAt == kNever && _f.smashLandsAt == kNever && now >= _f.wavesUntil
                && (!melee || now >= _f.handUntil) && !(_f.burning & (melee ? kBandNear : kBandMiddle))
                && !_f.seedsCalled && _f.seedsAt == kNever && _f.fallsAt == kNever && !_f.walls
                && !summons.HasEntry(NPC_MOLTEN_ELEMENTAL);
            GuidSet called;
            if (now < _f.wrathUntil)
            {
                called = _f.wrathOn;
                for (ObjectGuid const& guid : _f.wrathOn)
                    if (Player const* p = melee ? nullptr : ObjectAccessor::GetPlayer(*me, guid))
                        scene.circles.push_back(DungeonKit::PlaneOf(p));
            }
            for (Meteor const& m : _f.meteors)
                if (m.run->Active())
                    called.insert(m.run->Target());
            scene.called = [this, &called](Player* p)
            {
                return called.count(p->GetGUID()) || InTheAir(p->GetGUID())
                    || p->HasAura(MoltenCoreKit::SPELL_BRAND_BOMB) || p->HasAura(MoltenCoreKit::SPELL_BRAND_CHAIN_BOND)
                    || p->HasAura(MoltenCoreKit::SPELL_BRAND_FIRESWORN_MARK);
            };
            for (Trap const& t : _f.traps)
                scene.traps.push_back({ t.id, PlaneOf(t.at) });
            for (HeldPlaces const* other : { &_f.melee, &_f.healers, &_f.ranged })
                if (other != &group)
                    other->AddTo(scene.taken);
            scene.room = [](Vec2 at) { return Vec2{ at.x - kRagnarosCenter.x, at.y - kRagnarosCenter.y }; };
            scene.world = [](Vec2 at) { return Vec2{ at.x + kRagnarosCenter.x, at.y + kRagnarosCenter.y }; };
            _f.healers.AddTo(scene.healers);
            // Without a victim it stays as it was.
            if (Unit const* victim = me->GetVictim())
                _f.victimAtMouth = Floor::VictimAtMouth(_f.victimAtMouth,
                    DungeonKit::Distance(DungeonKit::PlaneOf(victim), scene.world(Floor::StripMiddle())));
            scene.atMouth = _f.victimAtMouth;
            scene.nearZ = kMajordomoAtRagnaros.z;
            scene.bounds = FloorBounds(kSlot);
            bool const had = !group.Given().empty();
            std::size_t const without = group.Without().size();
            bool const first = !group.Asked();
            group.Update(me, scene, Raid());
            if (had == !group.Given().empty() && without == group.Without().size() && !(first && group.Asked()))
                return;

            // Whoever got none: how far from him he fights on.
            std::string line;
            for (ObjectGuid const& guid : group.Without())
                if (Player const* p = ObjectAccessor::GetPlayer(*me, guid))
                    line += Acore::StringFormat(" {}@{:.0f}yd", p->GetName(), me->GetExactDist2d(p));
            LogCycle(melee ? "melee-places" : &group == &_f.healers ? "healer-places" : "ranged-places",
                Acore::StringFormat("{} at_mouth={} traps={}{}", group.Line(), _f.victimAtMouth ? 1 : 0,
                _f.traps.size(), line));
        }

        // ---- Magma Blast (stock) ------------------------------------------------------------------------------------

        void UpdateBlast(uint32 now, uint32 diff)
        {
            bool const nearBurns = (_f.burning & kBandNear)
                || (_f.nearBurnedAt != kNever && now < _f.nearBurnedAt + Tune::kBlastAfterNearMs);
            std::vector<Player*> const raid = Raid();
            bool const melee = std::any_of(raid.begin(), raid.end(), [this](Player const* p)
            {
                return !InTheAir(p->GetGUID()) && me->IsWithinMeleeRange(p);
            });
            _f.aloneMs = nearBurns || melee ? 0 : _f.aloneMs + diff;
            if (_f.aloneMs < Tune::kBlastEveryMs)
                return;

            _f.aloneMs = 0;
            Blast();
        }

        void Blast()
        {
            Player* on = me->GetVictim() ? me->GetVictim()->ToPlayer() : nullptr;
            if (!on)
                return;

            if (!std::exchange(_f.blastYelled, true))
                Talk(SAY_MAGMA_BLAST);
            ++_f.blasts;
            LogCycle("blast", Acore::StringFormat("on={}", on->GetName()));
            Hit({ on->GetGUID() }, Tune::kBlastPct, SPELL_MAGMA_BLAST, TAG_BLAST);
        }

        // ---- H7: Molten Seeds ---------------------------------------------------------------------------------------

        void SeedsStack()
        {
            // The pile forms where most of the raid is.
            std::vector<Player*> const raid = Raid();
            Player* middle = nullptr;
            std::size_t most = 0;
            for (Player* p : raid)
            {
                std::size_t const n = std::size_t(std::count_if(raid.begin(), raid.end(), [p](Player const* o)
                {
                    return p->GetExactDist2d(o) <= Tune::kSeedsCrowdYd;
                }));
                if (n > most)
                {
                    most = n;
                    middle = p;
                }
            }
            if (!middle)
                return;

            _f.seedsCalled = true;
            Talk(EMOTE_SEEDS);
            // Over open lava nobody is called to a pile; the seeds come all the same.
            std::optional<Position> const pile = Mechanic::DryFloorNear(me, middle->GetPosition());
            if (pile)
                _f.pile = Mechanic::Stack(me, Anchor(*pile), Tune::kSeedsStackYd, Ms(Tune::kSeedsStackMs))
                    .ZTolerance(Tune::kFloorZYd).Within(FloorBounds(kSlot)).Color(BossMechanics::Color::Green)
                    .Tag(TAG_SEEDS).Handle();
            LogCycle("seeds-stack", Acore::StringFormat("near={} pile={}", most, pile ? 1 : 0));
        }

        void Seeds()
        {
            if (!std::exchange(_f.seedsCalled, false) || _f.seedsAt != kNever)
                return;

            _f.pile = {};
            _f.seedsAt = FightMs() + Tune::kSeedsMs;
            _f.seeds.clear();
            std::vector<Vec2> spots;
            for (Player* p : Raid())
            {
                _f.seeds.push_back(p->GetPosition());
                spots.push_back(DungeonKit::PlaneOf(p));
                me->AddAura(SPELL_SEED_MARK, p);
            }
            if (!_f.seedSet)
                _f.seedSet = Mechanic::ZoneSet(me, BossMechanics::ZoneSets::Spec().ZTolerance(Tune::kFloorZYd))
                    .Color(BossMechanics::Color::Red).Tag(TAG_SEEDS).Handle();
            std::vector<Vec2> const rings = SeedRings(spots);
            for (Vec2 const& r : rings)
            {
                Position const at = SeedAt(_f.seeds, r);
                Mechanic::ZoneSetAdd(me, _f.seedSet, at, Tune::kSeedYd, Ms(Tune::kSeedsMs), 500ms);
                Look(at, SPELL_SEED_LOOK, Tune::kSeedsMs);
            }
            LogCycle("seeds", Acore::StringFormat("n={} rings={}", _f.seeds.size(), rings.size()));
        }

        Position SeedAt(std::vector<Position> const& seeds, Vec2 at) const
        {
            for (Position const& s : seeds)
                if (DungeonKit::Distance(PlaneOf(s), at) < 0.1f)
                    return OnGround(at, s.GetPositionZ());
            return OnGround(at, me->GetPositionZ());
        }

        void DropSeeds()
        {
            Drop(_f.pile);
            Drop(_f.seedSet);
            _f.seedsCalled = false;
            _f.seedsAt = kNever;
            _f.seeds.clear();
        }

        void UpdateSeeds(uint32 now)
        {
            if (now < _f.seedsAt)
                return;

            _f.seedsAt = kNever;
            std::vector<Position> const seeds = std::exchange(_f.seeds, {});
            if (seeds.empty())
                return;

            std::vector<Vec2> spots;
            for (Position const& s : seeds)
                spots.push_back(PlaneOf(s));
            for (Vec2 const& r : SeedRings(spots))
                Look(SeedAt(seeds, r), SPELL_SEED_BURST);

            uint32 left = 0;
            for (uint32 i = Targets(Tune::kElementalPer); i > 0; --i)
            {
                Position const& at = seeds[urand(0, uint32(seeds.size()) - 1)];
                if (Creature* add = me->SummonCreature(NPC_MOLTEN_ELEMENTAL, MoltenCoreKit::DrySpot(me, at),
                    TEMPSUMMON_CORPSE_TIMED_DESPAWN, kLookMs))
                {
                    ApplyAddHealth(add, Tune::kElementalHealth);
                    add->CastSpell(add, SPELL_ELEMENTAL_RISE, true);
                    ++left;
                }
            }

            // A player in several seeds takes each of them.
            std::map<uint32, GuidSet> by;
            for (Player* p : Raid())
                if (uint32 const n = SeedsOn(DungeonKit::PlaneOf(p), spots))
                    by[n].insert(p->GetGUID());
            uint32 hits = 0;
            for (auto const& [n, who] : by)
                hits += uint32(who.size());
            _f.seedHits += hits;
            LogCycle("seeds-burst", Acore::StringFormat("seeds={} hit={} elementals={}", seeds.size(), hits, left));
            uint32 const serial = _serial;
            for (auto const& [n, who] : by)
            {
                Hit(who, Tune::kSeedPct * float(n), SPELL_SEED_HIT, TAG_SEEDS);
                if (serial != _serial)
                    return;
            }
        }

        // ---- H8: Living Meteors -------------------------------------------------------------------------------------

        void Meteors(uint32 count)
        {
            std::vector<std::pair<Player*, Position>> const under = PickDry(count, true);
            if (under.empty())
            {
                LogCycle("meteors", "none: nobody near dry floor");
                return;
            }

            Talk(EMOTE_METEORS);
            _f.falls.clear();
            for (auto const& [p, at] : under)
            {
                MechanicRef ref = Mechanic::Circle(me, Anchor(at), Tune::kMeteorYd, Ms(Tune::kMeteorFallMs));
                Harm(ref, Tune::kMeteorPct, SPELL_METEOR_HIT, TAG_METEOR);
                ref.Color(BossMechanics::Color::Red);
                _f.falls.push_back(ref.Handle());
                _f.falling.push_back(at);
            }
            _f.fallsAt = FightMs() + Tune::kMeteorFallMs;
            Busy(Tune::kMeteorFallMs);
            LogCycle("meteors", Acore::StringFormat("n={} rolling={}", under.size(), _f.meteors.size()));
        }

        void UpdateMeteors(uint32 now, uint32 diff)
        {
            if (_f.meteorsDue && me->GetVictim())
            {
                _f.meteorsDue = false;
                Meteors(Targets(Tune::kMeteorPer));
            }
            if (now >= _f.fallsAt)
            {
                _f.fallsAt = kNever;
                _f.falls.clear();
                for (Position const& at : std::exchange(_f.falling, {}))
                {
                    Look(at, SPELL_METEOR_FALL);
                    Creature* body = me->SummonCreature(NPC_LIVING_METEOR, at, TEMPSUMMON_MANUAL_DESPAWN);
                    if (!body)
                        continue;

                    body->CastSpell(body, SPELL_METEOR_TRAIL, true);
                    Meteor m;
                    m.body = body->GetGUID();
                    m.restUntil = now + Tune::kMeteorRestMs;
                    _f.meteors.push_back(std::move(m));
                }
            }
            if (_f.meteors.empty())
                return;

            _f.leadMs += diff;
            bool const look = _f.leadMs >= kLeadPollMs;
            if (look)
                _f.leadMs = 0;
            GuidSet hunted;
            for (Meteor const& m : _f.meteors)
                if (m.run->Active())
                    hunted.insert(m.run->Target());
            for (Meteor& m : _f.meteors)
            {
                Creature* body = ObjectAccessor::GetCreature(*me, m.body);
                if (!body)
                {
                    m.led.Drop(me);
                    m.run->Stop(me);
                    m.body.Clear();
                    continue;
                }
                if (now >= m.doomedAt)
                {
                    RemoveTrap(m.trap, true);
                    BurnOut(m);
                    m.body.Clear();
                    ++_f.meteorsBroken;
                    Log("meteor-broken", Acore::StringFormat("trap={} armed={}", m.trap, _f.traps.size()));
                    continue;
                }
                if (m.run->Active() || m.doomedAt != kNever)
                    m.run->Update(me, diff);
                else if (now >= m.restUntil)
                    Send(m, body, hunted);
                if (!m.run->Active() || m.doomedAt != kNever)
                    m.led.Drop(me);
                else if (look)
                    Lead(m, body, now);
            }
            std::erase_if(_f.meteors, [](Meteor const& m) { return m.body.IsEmpty(); });

            for (auto const& [guid, target] : std::exchange(_f.touched, {}))
            {
                auto const it = std::find_if(_f.meteors.begin(), _f.meteors.end(), [&guid](Meteor const& m)
                {
                    return m.body == guid;
                });
                Creature* body = ObjectAccessor::GetCreature(*me, guid);
                if (it == _f.meteors.end() || !body)
                    continue;

                it->last = target;
                it->restUntil = now + Tune::kMeteorRestMs;
                body->StopMoving();
                body->CastSpell(body, SPELL_METEOR_TOUCH, true);
                ++_f.touches;
                std::vector<Player*> const near = MoltenCoreKit::LivingPlayers(body, Tune::kMeteorYd);
                LogCycle("meteor-touch", Acore::StringFormat("hit={}", near.size()));
                uint32 const serial = _serial;
                Hit(GuidsOf(near), Tune::kMeteorPct, SPELL_METEOR_HIT, TAG_METEOR);
                if (serial != _serial)
                    return;
            }
        }

        // After a new player: never his tank; the rest is MeteorPreyOf's.
        void Send(Meteor& m, Creature* body, GuidSet& hunted)
        {
            std::vector<Player*> const players = Pick(kAllPlayers, true);
            std::vector<MeteorPrey> views;
            for (Player const* p : players)
                views.push_back({ p->GetExactDist2d(body), p->GetGUID() != m.last && !hunted.count(p->GetGUID()) });
            std::optional<std::size_t> const prey = MeteorPreyOf(views, urand(0, 1000));
            if (!prey)
                return;

            Player* const one = players[*prey];
            if (m.run->Start(me, body, one, MeteorRun(Tune::kMeteorFleeYd, SPELL_METEOR_MARK, Touched())))
                hunted.insert(one->GetGUID());
        }

        MeteorTouched Touched()
        {
            return [this, serial = _serial](Creature* chaser, Unit* target)
            {
                if (serial == _serial && chaser)
                    _f.touched.emplace_back(chaser->GetGUID(), target ? target->GetGUID() : ObjectGuid::Empty);
            };
        }

        // Section 7 #29 A: a hunted bot draws its meteor in front of a trap for the next Wrath (RagnarosLead.h). Not
        // while anything else is about to burn or calls the raid, nor when that bot carries the Wrath itself or is the
        // one sent to clear a trap.
        void Lead(Meteor& m, Creature* body, uint32 now)
        {
            ObjectGuid const prey = m.run->Target();
            bool const falling = now < _f.wrathUntil;
            uint32 const next = _f.clock.NextAt(Beat::Wrath);
            LedMeteor::Scene scene;
            scene.landsInMs = falling ? _f.wrathUntil - now : next == kNever ? kNever
                : (std::min(_f.wrathDue, next) > now ? std::min(_f.wrathDue, next) - now : 0) + Tune::kWrathMs;
            scene.allowed = Heroic() && _f.pose == Pose::Up && _f.burnsAt == kNever && _f.smashLocksAt == kNever
                && _f.smashLandsAt == kNever && !_f.seedsCalled && _f.seedsAt == kNever && !InTheAir(prey)
                && !Tossed(body) && !(falling && _f.wrathOn.count(prey)) && !(_f.offered && prey == _f.offeredTo);
            if (scene.allowed && scene.landsInMs <= Tune::kLeadLongestMs)
                scene.traps = TrapSpots();
            scene.barred = _f.offered;      // the off tank's to clear: no goal, but still to be kept clear of
            scene.markAura = SPELL_METEOR_MARK;
            scene.bounds = FloorBounds(kSlot);
            scene.touched = Touched();
            bool const led = m.led.Active();
            MeteorLead::Step const step = m.led.Update(me, body, *m.run, scene, Raid());
            if (step == MeteorLead::Step::Go && !led)
            {
                ++_f.meteorsLed;
                LogCycle("meteor-lead", Acore::StringFormat("trap={} lands_in={}", m.led.Trap(), scene.landsInMs));
            }
        }

        void BurnOut(Meteor& m)
        {
            m.led.Drop(me);
            m.run->Stop(me);
            if (Creature* body = ObjectAccessor::GetCreature(*me, m.body))
            {
                Look(body->GetPosition(), SPELL_METEOR_TOUCH);
                body->DespawnOrUnsummon();
            }
        }

        // ---- the rest -----------------------------------------------------------------------------------------------

        // Majordomo's scene is over, or a GM pulls him out of it.
        void FinishIntro(bool zone)
        {
            _intro = Intro::Done;
            me->RemoveAurasDueToSpell(SPELL_STOCK_SUBMERGED);
            me->RemoveAurasDueToSpell(SPELL_STOCK_FADE);
            Surface(false);
            if (zone)
                DoZoneInCombat();
        }

        // He does not chase, so nothing else turns him.
        void FaceTank(uint32 diff)
        {
            _f.faceMs += diff;
            if (_f.faceMs < kFaceEveryMs)
                return;

            _f.faceMs = 0;
            Unit* victim = me->GetVictim();
            if (victim && !me->HasInArc(DungeonKit::kPi / 36.f, victim))
                me->SetFacingToObject(victim);
        }

        // The raid groups with a living ranged bot in the room, once for each such bot: (group, bot).
        std::vector<std::pair<uint8, uint64>> RangedBots() const
        {
            std::vector<std::pair<uint8, uint64>> out;
            BossMechanics::RoleProvider const& roles = BossMechanics::GetRoleProvider();
            for (Player* p : Raid())
                if (IsBotPlayer(p) && roles.Get(me, p) == BossMechanics::Role::Damage
                    && !BossMechanics::IsMeleeDamageDealer(p))
                    out.emplace_back(p->GetSubGroup(), p->GetGUID().GetRawValue());
            return out;
        }

        // Section 7 #30 A: the descriptor has no entry for a group, so each of its ranged bots gets one of its own.
        void DescribeGroups(BossMechanics::Descriptor& d, std::vector<SonView> const& sons)
        {
            if (sons.empty())
            {
                _f.groupSons.clear();
                return;
            }

            std::vector<std::pair<uint8, uint64>> const bots = RangedBots();
            std::vector<uint8> groups;
            for (auto const& [group, bot] : bots)
                groups.push_back(group);
            _f.groupSons = SonsByGroup(sons, std::move(groups), _f.groupSons);
            for (auto const& [group, bot] : bots)
                for (GroupSon const& g : _f.groupSons)
                    if (g.group == group)
                        d.targets.push_back(BossMechanics::TargetEntry::ForUnit(g.son, Tune::kSonGroupPrio,
                            BossMechanics::Who::Ranged).AoeOk().OnlyFor(bot));
        }

        void Describe()
        {
            BossMechanics::Descriptor d;
            d.tauntSwaps.emplace_back(me->GetEntry(), uint32(SPELL_BURNING_WOUND), uint8(Tune::kWoundSwap));
            d.targets.push_back(BossMechanics::TargetEntry(NPC_MOLTEN_ELEMENTAL, 5, BossMechanics::Who::Dps).AoeOk());
            d.ignores.emplace_back(uint32(NPC_LIVING_METEOR));

            std::vector<SonView> sons;
            for (Son const& s : _f.sons)
                if (Creature* son = ObjectAccessor::GetCreature(*me, s.guid))
                    if (son->IsAlive())
                        sons.push_back({ s.guid.GetRawValue(), son->GetHealthPct(), son->GetExactDist2d(&_f.buried) });
            for (bool const ranged : { false, true })
            {
                int8 prio = Tune::kSonPrio;
                for (uint64 const guid : SonOrder(sons, ranged))
                    d.targets.push_back(BossMechanics::TargetEntry::ForUnit(guid, prio--, ranged
                        ? BossMechanics::Who::Ranged : BossMechanics::Who::Melee).AoeOk());
            }
            DescribeGroups(d, sons);
            // The bots slow and stun the nearest to the hammer, one bot at a time. No HoldEntry with it: Frostbolt and
            // the like slow too, and the rotations would lose them.
            for (uint64 const guid : SonsToControl(sons))
                d.controls.push_back(BossMechanics::ControlEntry::Kinds(NPC_SON_OF_FLAME, kSonControls).OnUnit(guid));
            if (_package)
                _package->DescribeExtra(*this, d);
            Mechanic::Describe(me, std::move(d));
        }

        std::string Counters() const
        {
            return Acore::StringFormat("stage={} smashes={} wave_hits={} traps={} tripped={} cleared={} throws={} "
                "lava={} flame_hits={} splits={} sons_killed={} supernovas={} blasts={} walls={} seed_hits={} "
                "meteor_touches={} meteors_thrown={} meteors_broken={} lined_up={} named_again={} led={} "
                "wraths_dropped={}", _f.stage,
                _f.smashes, _f.waveHits, _f.trapsLaid, _f.trapsTripped, _f.trapsCleared, _f.throws, _f.lavaLandings,
                _f.flameHits, _f.splits, _f.sonsKilled, _f.novas, _f.blasts, _f.walls, _f.seedHits, _f.touches,
                _f.meteorsThrown, _f.meteorsBroken, _f.linedUp, _f.aimedAgain, _f.meteorsLed, _f.wrathsDropped);
        }

        FightState _f;
        uint32 _serial = 0;
        Intro _intro = Intro::Waiting;
        uint32 _introMs = 0;
        std::unique_ptr<SevenRunesPackage> _package;
        DungeonKit::ArenaGuard _arena;
    };

    // The Sons of Flame and the Living Meteors: he moves them (MovePoint, FixatedRunner), they hit nobody and never
    // leave on their own.
    struct npc_mcore_ragnaros_add : public ScriptedAI
    {
        explicit npc_mcore_ragnaros_add(Creature* creature) : ScriptedAI(creature)
        {
            me->SetCombatMovement(false);
            me->SetReactState(REACT_PASSIVE);
        }

        void AttackStart(Unit* /*who*/) override { }
        void MoveInLineOfSight(Unit* /*who*/) override { }
        void EnterEvadeMode(EvadeReason /*why*/) override { }
        void UpdateAI(uint32 /*diff*/) override { NoAssist(me); }
    };

    // H7: plain melee, and it leaves the fight with him.
    struct npc_mcore_molten_elemental : public ScriptedAI
    {
        explicit npc_mcore_molten_elemental(Creature* creature) : ScriptedAI(creature) { }

        void EnterEvadeMode(EvadeReason why) override
        {
            InstanceScript* const instance = me->GetInstanceScript();
            DungeonKit::RaidBossAI const* const boss = instance ? DungeonKit::RaidAIOf(instance->GetCreature(kSlot))
                : nullptr;
            if (me->IsAlive() && boss && boss->InFight())
            {
                DoZoneInCombat();
                return;
            }

            ScriptedAI::EnterEvadeMode(why);
        }

        void UpdateAI(uint32 /*diff*/) override
        {
            NoAssist(me);
            if (UpdateVictim())
                DoMeleeAttackIfReady();
        }
    };

    // ---- `.dbtest mc ragnaros` --------------------------------------------------------------------------------------

    boss_ragnaros_rework* FindAI(ChatHandler* handler)
    {
        Creature* boss = McTest::FindBoss(handler, NPC_RAGNAROS);
        if (!boss)
            return nullptr;

        boss_ragnaros_rework* ai = boss->IsAIEnabled ? dynamic_cast<boss_ragnaros_rework*>(boss->AI()) : nullptr;
        if (!ai || !ai->InFight())
        {
            handler->SendErrorMessage("Ragnaros is not in a fight (or runs another script).");
            return nullptr;
        }
        return ai;
    }

    bool HandleState(ChatHandler* handler)
    {
        boss_ragnaros_rework* ai = FindAI(handler);
        if (!ai)
            return false;

        handler->SendSysMessage(ai->StateLine());
        handler->SendSysMessage(ai->FightLine());
        if (SevenRunesPackage const* package = ai->Package())
            handler->SendSysMessage(package->Describe());
        return true;
    }

    template <void (boss_ragnaros_rework::*Mech)()>
    bool HandleFire(ChatHandler* handler)
    {
        boss_ragnaros_rework* ai = FindAI(handler);
        if (!ai)
            return false;

        (ai->*Mech)();
        return true;
    }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "", McTest::BossRun<kSlot>, SEC_GAMEMASTER, Console::No },
            { "info", McTest::BossInfo<kSlot>, SEC_GAMEMASTER, Console::No },
            { "hardmode", McTest::ArmHardMode, SEC_GAMEMASTER, Console::No },
            { "state", HandleState, SEC_GAMEMASTER, Console::No },
            { "smash", HandleFire<&boss_ragnaros_rework::TestSmash>, SEC_GAMEMASTER, Console::No },
            { "trap", HandleFire<&boss_ragnaros_rework::TestTrap>, SEC_GAMEMASTER, Console::No },
            { "clear", HandleFire<&boss_ragnaros_rework::TestClear>, SEC_GAMEMASTER, Console::No },
            { "wrath", HandleFire<&boss_ragnaros_rework::TestWrath>, SEC_GAMEMASTER, Console::No },
            { "hand", HandleFire<&boss_ragnaros_rework::TestHand>, SEC_GAMEMASTER, Console::No },
            { "split", HandleFire<&boss_ragnaros_rework::TestSplit>, SEC_GAMEMASTER, Console::No },
            { "flames", HandleFire<&boss_ragnaros_rework::TestFlames>, SEC_GAMEMASTER, Console::No },
            { "wall", HandleFire<&boss_ragnaros_rework::TestWall>, SEC_GAMEMASTER, Console::No },
            { "seeds", HandleFire<&boss_ragnaros_rework::TestSeeds>, SEC_GAMEMASTER, Console::No },
            { "meteor", HandleFire<&boss_ragnaros_rework::TestMeteor>, SEC_GAMEMASTER, Console::No },
            { "blast", HandleFire<&boss_ragnaros_rework::TestBlast>, SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

namespace McRagnaros
{
    namespace
    {
        SevenRunesFactory& Factory()
        {
            static SevenRunesFactory factory;
            return factory;
        }
    }

    void RegisterSevenRunes(SevenRunesFactory factory)
    {
        Factory() = std::move(factory);
    }

    bool SevenRunesRegistered()
    {
        return static_cast<bool>(Factory());
    }

    std::unique_ptr<SevenRunesPackage> CreateSevenRunes(RagnarosFight& fight)
    {
        return SevenRunesRegistered() ? Factory()(fight) : nullptr;
    }

    RagnarosFight* FindRagnarosFight(Map* map)
    {
        InstanceMap* const instanceMap = map && map->GetId() == kMapMoltenCore ? map->ToInstanceMap() : nullptr;
        InstanceScript* const instance = instanceMap ? instanceMap->GetInstanceScript() : nullptr;
        Creature* const boss = instance ? instance->GetCreature(kSlot) : nullptr;
        boss_ragnaros_rework* const ai = boss && boss->IsAIEnabled ? dynamic_cast<boss_ragnaros_rework*>(boss->AI())
            : nullptr;
        return ai && ai->InFight() ? ai : nullptr;
    }
}

void AddSC_boss_ragnaros_rework()
{
    RegisterDungeonReworkCreatureAI(boss_ragnaros_rework, kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_mcore_ragnaros_add, kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_mcore_molten_elemental, kInstanceScriptName);
    McTest::RegisterBoss(kBossKeys[kSlot], TestCommands());
}
