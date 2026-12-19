/*
 * mod-dungeon-bosses, Sunken Temple D3: Morphaz (5719) and Hazzas (5722), the dream. Build spec
 * docs/dungeons/sunken-temple-rework.md "Morphaz and Hazzas" (S:757-925, Build spec 905); handoff section 3.5 D3
 * digest, 3.6, 3.8, 3.11 (P1, P2, P7, P9, P13), 3.12 and section 10. WP-S0's shell (the slots, the arena guard,
 * NoAssist, the pull and death lines, `.dbtest sunk pair info`) is kept; bound by apps/dbc-tools
 * source/npcs/sunken_temple/morphaz_hazzas.py. Pure rules and numbers: MorphazHazzasLogic.h.
 *
 * One health pool (DungeonKit::SharedHealthPool, 340,000 / 390,000), two bodies on the ring's south point: Hazzas
 * awake (phase 1), Morphaz in the dream (phase 2, set here at every reset; his dream body CDI 12820 at scale 0.667).
 * Hazzas leads: he owns the dream (DungeonKit::DreamWorld), the dreamers' stand-ins (DreamStandIns, Wake Up), the
 * pool, the fires' ZoneSet, every timer and every registry shape; Morphaz is a passive body that forwards his hits
 * (the shell first, then the pool) and casts the Slumber's bar.
 *
 *   Corrupted Breath  first 5 s, every 10 s: a 2 s bar and a 45 x 12 yd Frontal (40% / 50% Nature, Weakened); the
 *                     tank still in front at its end takes the same percent of the tank row (tag 1450)
 *   Animate Flame     first 5 s, every 15 s: a 5 yd circle under a random awake player, 2 s (40% / 50% Fire,
 *                     Weakened), then fire there for 40 s, 5% a second (one ZoneSet, rule 154; tag 1451)
 *   Lucid Dreaming    first 20 s, every 40 s: a 4 s bar with a yell and an emote; the bots' Soak of 2 (tank and healer)
 *                     on the fire nearest Hazzas (tag 1452). At its end everyone present not in a live fire dreams
 *                     15 s (+100% damage done, a stand-in in the waking world); the others get On Fire!!
 *   Eternal Slumber   at the landing, Morphaz's 12 s bar behind a shell (13,000 / 50,000; the shell takes his hits
 *                     before the pool). Broken: the bar stops. Its clock ends: the burst (normal 50% to the dreamers,
 *                     who wake; heroic 40% grown by Nightmare's Fury to everyone in both worlds) and the pool heals 5%
 *                     (normal 3 times at most; tags 1454, 1455)
 *   Falling Rocks     while anyone dreams: 2 s after, then every 4 s, a 4 yd circle on a random dreamer (40% / 50%,
 *                     Weakened, the dream side only; tag 1453)
 *   Nobody awake      every present player dreams: 10% to each dreamer every 2 s (tag 1457); Hazzas holds his evade
 *                     (rule 77) and runs the dream's beats
 *   Wake Up           an awake human touches a dreamer's stand-in: the dreamer wakes (bots never, S:919)
 *   Nightmare's Fury  heroic: +10% damage done on both every 10 s, no cap (every registry hit through FuryPct)
 *
 * Death and loot (section 7 #2 A, rule 150): the pool kills Morphaz, then Hazzas, in one tick; Morphaz's corpse goes
 * to the waking world (phase 1, his own model) with the class quest items; the pair's list is Hazzas's. Every line
 * the pair says goes map-wide (both worlds hear it). Every firing logs one INFO line "sunken-temple-build pair
 * <mechanic> hp=<pct> t=<s> ..."; the fight ends with one summary line (rule 156); `.dbtest sunk pair
 * info|state|breath|flame|lucid|slumber|rocks|wake` fires one on demand.
 * Mirrored stock code (AGENTS.md credit rule): none; the dream is this repo's kit (KT-WC, KT-ST).
 */

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "CreatureTextMgr.h"
#include "DungeonKit.h"
#include "DungeonKitBarLatch.h"
#include "DungeonKitDream.h"
#include "DungeonKitDreamWake.h"
#include "DungeonKitPool.h"
#include "InstanceScript.h"
#include "Map.h"
#include "MechanicDescriptor.h"
#include "MorphazHazzasLogic.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "Random.h"
#include "ScriptedCreature.h"
#include "SpellInfo.h"
#include "StringFormat.h"
#include "SunkenTempleRework.h"
#include "SunkenTempleShared.h"
#include "SunkenTempleTestCommand.h"
#include "TemporarySummon.h"
#include <array>
#include <cmath>
#include <iterator>
#include <limits>
#include <string>
#include <utility>
#include <vector>

using namespace Acore::ChatCommands;
using namespace SunkenTempleRework;
using namespace MorphazHazzas;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;
using DungeonKit::DreamSide;
using DungeonKit::DreamWake;

namespace
{
    constexpr uint64 kNever = std::numeric_limits<uint64>::max();

    Milliseconds Ms(uint64 ms)
    {
        return Milliseconds(ms);
    }

    // The latch's own bar ids (rule 86). Every bar must land: none is kickable (no kick in boss data).
    enum PairBars : uint32
    {
        BAR_BREATH  = 1,
        BAR_LUCID   = 2,
        BAR_SLUMBER = 3,
    };

    constexpr DungeonKit::BarSpec kBreathBar{ .spell = SPELL_CORRUPTED_BREATH, .tag = BAR_BREATH,
        .name = "corrupted-breath", .kickable = false, .retryMs = Tune::kRetryMs };
    constexpr DungeonKit::BarSpec kLucidBar{ .spell = SPELL_LUCID_DREAMING, .tag = BAR_LUCID,
        .name = "lucid-dreaming", .kickable = false, .retryMs = Tune::kRetryMs };
    constexpr DungeonKit::BarSpec kSlumberBar{ .spell = SPELL_ETERNAL_SLUMBER, .tag = BAR_SLUMBER,
        .name = "eternal-slumber", .kickable = false, .retryMs = Tune::kRetryMs };

    // Every line of the pair goes to the whole map: a creature's text is phase-filtered, and both worlds must hear
    // Hazzas's song and Morphaz's Slumber.
    void Say(Creature* speaker, uint8 group)
    {
        if (speaker && speaker->IsInWorld())
            sCreatureTextMgr->SendChat(speaker, group, nullptr, CHAT_MSG_ADDON, LANG_ADDON, TEXT_RANGE_MAP);
    }

    // The leader's hooks Morphaz's body calls (defined after boss_hazzas_rework).
    bool PairLive(Creature* any);
    uint32 PairClockMs(Creature* any);
    void MorphazTick(Creature* morphaz);
    void MorphazDamage(Creature* morphaz, Unit* attacker, uint32& damage, DamageEffectType type);
    void MorphazHeal(Creature* morphaz, Unit* healer, uint32& heal);
    void MorphazEngaged(Creature* morphaz, Unit* who);
    void MorphazBarEnded(Creature* morphaz, DungeonKit::BarResult const& r);
}

// ---------------------------------------------------------------------------------------------------------------------
// Morphaz: the dream body. Passive (no melee, no chase), in the dream phase, wearing the translucent twin. His hits go
// to Hazzas's fight (the shell first, then the pool); while the pair fights, his end is Hazzas's (EndPair).
// ---------------------------------------------------------------------------------------------------------------------
struct boss_morphaz_rework : public BossAI
{
    explicit boss_morphaz_rework(Creature* creature)
        : BossAI(creature, SLOT_MORPHAZ), _bars(kLogDungeon, kKey)
    {
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Encounter
    // ----------------------------------------------------------------------------------------------------------------
    void Reset() override
    {
        _bars.Reset();
        _Reset();
        if (!me->IsAlive())
            return;
        me->SetFullHealth();    // rule 47 (RB-71)
        me->SetReactState(REACT_PASSIVE);
        me->RemoveAurasDueToSpell(SPELL_SLUMBER_SHELL);
        me->RemoveAurasDueToSpell(SPELL_NIGHTMARES_FURY);
        EnterTheDream();
    }

    void AttackStart(Unit* /*who*/) override { }       // he only casts: no melee, no chase

    void JustEngagedWith(Unit* who) override
    {
        BossAI::JustEngagedWith(who);
        if (!me->IsEngaged())
            return;     // BossAI evaded
        MorphazEngaged(me, who);    // a GM's pull of the dream body pulls the pair (a dreamer's hit changes nothing)
    }

    void EnterEvadeMode(EvadeReason why) override
    {
        if (PairLive(me))
            return;     // the pair's fight owns his end: an empty dream is no evade (Hazzas calls EndPair)
        _bars.Cancel(me);
        BossAI::EnterEvadeMode(why);
        if (me->IsAlive())
        {
            me->SetFullHealth();    // rule 47 (RB-71)
            EnterTheDream();
        }
    }

    void JustDied(Unit* killer) override
    {
        LogFiring(me, kKey, "morphaz-death", PairClockMs(me), Acore::StringFormat("killer={} phase=1",
            killer ? killer->GetName() : "none"));
        _bars.Reset();
        me->RemoveAurasDueToSpell(SPELL_SLUMBER_SHELL);
        // Rule 150, section 7 #2 A: the corpse with the class quest items lies in the waking world, as himself.
        me->SetPhaseMask(PHASEMASK_NORMAL, true);
        me->DeMorph();
        BossAI::JustDied(killer);
    }

    void DamageTaken(Unit* attacker, uint32& damage, DamageEffectType type, SpellSchoolMask /*mask*/) override
    {
        MorphazDamage(me, attacker, damage, type);      // the shell, then the pool (MorphazHazzasLogic.h ShellTake)
    }

    void HealReceived(Unit* healer, uint32& heal) override
    {
        MorphazHeal(me, healer, heal);
    }

    void JustSummoned(Creature* /*summon*/) override { }     // he summons nothing; nothing is zoned in

    void OnSpellCast(SpellInfo const* spell) override
    {
        BossAI::OnSpellCast(spell);
        if (auto r = _bars.OnSpellCast(me, spell))
            MorphazBarEnded(me, *r);
    }

    void OnSpellFailed(SpellInfo const* spell) override
    {
        BossAI::OnSpellFailed(spell);
        if (auto r = _bars.OnSpellFailed(me, spell))
            MorphazBarEnded(me, *r);
    }

    void UpdateAI(uint32 /*diff*/) override
    {
        SunkenTempleRework::NoAssist(me);   // rule 29, LESSONS L1: every tick, before UpdateVictim
        if (auto r = _bars.Check(me))       // every tick (rule 86)
            MorphazBarEnded(me, *r);
        MorphazTick(me);                    // the pool keeps him on its mirror (and runs its death tick)
        if (!me->IsAlive())
            return;
        UpdateVictim();                     // passive: no swing; out of combat with the pair live is no evade
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Hazzas's calls
    // ----------------------------------------------------------------------------------------------------------------

    // Phase 2 and the dream body (VR: CDI 12820, the x1.5 twin, at object scale 0.667 of his own).
    void EnterTheDream()
    {
        me->SetPhaseMask(DungeonKit::kDreamPhase, me->IsInWorld());
        me->SetDisplayId(Tune::kDreamBodyDisplay, Tune::kDreamBodyScale * me->GetNativeObjectScale());
    }

    // Eternal Slumber: the emote, the shell's look and the 12 s bar (Hazzas's clock decides the end).
    DungeonKit::BarStart BeginSlumber()
    {
        Say(me, TEXT_MORPHAZ_SLUMBER);
        me->CastSpell(me, SPELL_SLUMBER_SHELL, true);
        return _bars.Start(me, me, kSlumberBar);
    }

    void EndSlumber(bool broken)
    {
        me->RemoveAurasDueToSpell(SPELL_SLUMBER_SHELL);
        if (broken)
        {
            _bars.Cancel(me);       // his own interrupt, never a kick
            Say(me, TEXT_MORPHAZ_SHELL_BROKEN);
        }
        else
            Say(me, TEXT_MORPHAZ_SLUMBER_DONE);
    }

    // The pair's fight ended another way than the pool's death tick (a wipe, an evade, a new pull's cleanup).
    void EndPair()
    {
        if (!me->IsAlive())
            return;
        _bars.Cancel(me);
        _bars.Reset();
        me->RemoveAurasDueToSpell(SPELL_SLUMBER_SHELL);
        me->RemoveAurasDueToSpell(SPELL_NIGHTMARES_FURY);
        if (me->IsEngaged())
            EnterEvadeMode(EVADE_REASON_OTHER);
        else if (instance && instance->GetBossState(SLOT_MORPHAZ) != DONE)
            instance->SetBossState(SLOT_MORPHAZ, NOT_STARTED);
        me->SetFullHealth();
        EnterTheDream();
    }

    char const* BarName() const { return _bars.Name(); }

private:
    DungeonKit::BarLatch _bars;
};

// ---------------------------------------------------------------------------------------------------------------------
// Hazzas: the waking drake and the fight's owner.
// ---------------------------------------------------------------------------------------------------------------------
struct boss_hazzas_rework : public BossAI
{
    enum class TestMechanic : uint8
    {
        Breath,
        Flame,
        Lucid,
        Slumber,
        Rocks,
        Wake,
    };

    explicit boss_hazzas_rework(Creature* creature)
        : BossAI(creature, SLOT_HAZZAS), _arena(ArenaFor(SLOT_HAZZAS), LeashOptions(kKey)), _bars(kLogDungeon, kKey),
          _bounds(FloorBounds(SLOT_HAZZAS)), _pool(PoolSpec())
    {
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Encounter
    // ----------------------------------------------------------------------------------------------------------------
    void Reset() override
    {
        Cleanup(DreamWake::Reset);
        _Reset();
        if (me->IsAlive())
            me->SetFullHealth();    // rule 47 (RB-71)
    }

    void JustEngagedWith(Unit* who) override
    {
        BossAI::JustEngagedWith(who);
        if (!me->IsEngaged())
            return;     // BossAI evaded

        Cleanup(DreamWake::Reset);      // a `.dbtest` firing out of combat may have left something behind
        _heroic = DungeonKit::IsHeroicMap(me);
        BossMechanics::EncounterOptions options;
        options.bossStateId = SLOT_HAZZAS;
        Mechanic::BeginEncounter(me, options);
        _arena.Engage(me);
        ArmDream();

        // One pool: Morphaz first, so the death tick kills him first (his corpse, then Hazzas's).
        Creature* morphaz = Morphaz();
        bool const morphazUp = morphaz && morphaz->IsAlive();
        _pool.ClearMembers();
        if (morphazUp)
            _pool.Add(morphaz);
        _pool.Add(me);
        _pool.Engage(me);
        if (instance && morphazUp && instance->GetBossState(SLOT_MORPHAZ) != DONE)
            instance->SetBossState(SLOT_MORPHAZ, IN_PROGRESS);

        // The fires: one ZoneSet for the fight (rule 154), awake side only, 5% a second (never grown: designer
        // question 2). NoCross stays (ruling #4 A, R-1 GA-m6 and BOT Q1): a bot that walks through a fire before the
        // Lucid landing would stand in it and stay awake, so bots wait a fire out rather than route through it; the
        // claimer still gets in (LiftForClaimer).
        MechanicRef fires = Mechanic::ZoneSet(me, BossMechanics::ZoneSets::Spec().Tick(Ms(Tune::kFireTickMs)));
        fires.Damage(Tune::kFirePct).TankDamage(Tune::kFirePct).School(SPELL_SCHOOL_FIRE)
            .Spell(SPELL_ANIMATE_FLAME_FIRE).Within(_bounds).Tag(TAG_ANIMATE_FLAME).NoCross();
        DungeonKit::ApplySide(fires, DreamSide::Awake, SPELL_DREAMING);
        _fireSet = fires.Handle();

        Describe();
        OnBossPull(me, kKey);
        Say(me, TEXT_HAZZAS_AGGRO);
        _breathAt = Tune::kBreathFirstMs;
        _flameAt = Tune::kFlameFirstMs;
        _lucidAt = Tune::kLucidFirstMs;
        _live = true;
        Log("engage", Acore::StringFormat("heroic={} who={} pool={} morphaz={} shell={} fire-set={}", _heroic ? 1 : 0,
            who ? who->GetName() : "-", _pool.Max(), morphazUp ? 1 : 0, Tune::kShell(_heroic),
            _fireSet.IsValid() ? 1 : 0));
    }

    void EnterEvadeMode(EvadeReason why) override
    {
        if (_live && _dream.Armed() && _dream.HoldsEvade(me, why))
            return;     // rule 77: a living group member dreams; he holds (the dream's beats run on)
        if (_live)
            Summary("evade");
        Cleanup(DreamWake::Evade);
        BossAI::EnterEvadeMode(why);
        if (me->IsAlive())
            me->SetFullHealth();    // rule 47 (RB-71)
    }

    void JustDied(Unit* killer) override
    {
        Say(me, TEXT_HAZZAS_DEATH);
        if (_live)
            Summary("death");
        LogFiring(me, kKey, "death", uint32(_now), Acore::StringFormat("killer={}",
            killer ? killer->GetName() : "none"));
        Cleanup(DreamWake::OwnerDied);
        BossAI::JustDied(killer);
    }

    void DamageTaken(Unit* attacker, uint32& damage, DamageEffectType type, SpellSchoolMask /*mask*/) override
    {
        _pool.DamageTaken(me, attacker, damage, type);
    }

    void HealReceived(Unit* healer, uint32& heal) override
    {
        _pool.HealReceived(me, healer, heal);
    }

    // The flame stalkers and the stand-ins are never zoned into the fight (BossAI's summon list is not used; the kit
    // makes each stand-in safe, a stalker is not attackable).
    void JustSummoned(Creature* /*summon*/) override { }

    void OnSpellCast(SpellInfo const* spell) override
    {
        BossAI::OnSpellCast(spell);
        if (auto r = _bars.OnSpellCast(me, spell))
            OnBarEnded(*r);
    }

    void OnSpellFailed(SpellInfo const* spell) override
    {
        BossAI::OnSpellFailed(spell);
        if (auto r = _bars.OnSpellFailed(me, spell))
            OnBarEnded(*r);
    }

    void UpdateAI(uint32 diff) override
    {
        SunkenTempleRework::NoAssist(me);   // rule 29, LESSONS L1: every tick, before UpdateVictim
        if (auto r = _bars.Check(me))       // every tick, before any gate (rule 86)
            OnBarEnded(*r);
        bool const fighting = UpdateVictim();
        ShareLootRecipient();
        _pool.Update(me);                   // the mirror, and the death tick once the pool is empty
        if (!me->IsAlive())
            return;
        if (!_live || (!fighting && !_dream.Holding(me)))
            return;
        if (fighting && !_arena.Update(me, diff))
            return;     // off the arena, or nobody on it for 10 s: evading (the release wakes everyone)

        // The dream's beats run every tick, fighting or holding (rule 77: every living player dreams).
        _now += diff;
        _dream.Update(me, diff);
        _standIns.Update(me, _dream, diff);
        DrainWakes();
        UpdateFires();
        UpdateFury();
        UpdateShell();
        UpdateDreamSide();
        if (!_live || !fighting)
            return;

        if (_breathHitAt != kNever && _now >= _breathHitAt)
            BreathTankHit();
        if (!_bars.Busy(me))
        {
            if (_now >= _lucidAt)
                StartLucid();
            else if (_now >= _breathAt)
                StartBreath();
        }
        if (_now >= _flameAt)
            CastFlame();
        if (!_bars.Busy(me))
            DoMeleeAttackIfReady();
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Morphaz's body (the hooks below the struct)
    // ----------------------------------------------------------------------------------------------------------------
    bool Live() const { return _live; }
    uint64 ClockMs() const { return _now; }

    // The shell takes the hit first (MorphazHazzasLogic.h ShellTake: exact, the script's order); the rest goes to
    // the pool. A break is handled on Hazzas's next tick (the bar's stop, the yell).
    void MorphazHit(Creature* morphaz, Unit* attacker, uint32& damage, DamageEffectType type)
    {
        if (!_live)
            return;
        if (_shellUp && _shellLeft > 0 && damage > 0)
        {
            ShellHit const hit = ShellTake(_shellLeft, damage);
            _shellLeft = hit.left;
            _shellAbsorbed += hit.absorbed;
            damage = hit.through;
            if (hit.broke)
                _shellBroke = true;
            if (damage == 0)
                return;
        }
        _pool.DamageTaken(morphaz, attacker, damage, type);
    }

    void MorphazHealed(Creature* morphaz, Unit* healer, uint32& heal)
    {
        _pool.HealReceived(morphaz, healer, heal);
    }

    void MorphazUpdate(Creature* morphaz)
    {
        ShareLootRecipient();
        _pool.Update(morphaz);
    }

    // GA-m5: the pool kills Morphaz through Unit::Kill, and only player damage on him sets his loot recipient; one
    // nobody hit (all bots, solo) would lie unlootable with the class quest items. Before any pool tick he takes
    // Hazzas's recipient when he has none.
    void ShareLootRecipient()
    {
        if (!_live)
            return;
        Creature* morphaz = Morphaz();
        if (!morphaz || !morphaz->IsAlive() || morphaz->hasLootRecipient())
            return;
        if (Player* recipient = me->GetLootRecipient())
            morphaz->SetLootRecipient(recipient);
    }

    void MorphazBar(DungeonKit::BarResult const& r)
    {
        if (!_live || r.Landed())
            return;
        // The bar is the look; the Slumber's end is Hazzas's clock (_slumberEndAt), so a lost bar changes nothing.
        Log("slumber-bar", Acore::StringFormat("end={} shell={}/{} (the clock still ends it)", uint32(r.end),
            _shellLeft, _shellMax));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // `.dbtest sunk pair` entry points
    // ----------------------------------------------------------------------------------------------------------------
    std::string TestFire(TestMechanic mechanic)
    {
        if (!me->IsEngaged() || !_live)
            return "Hazzas must be in combat (the fight's clock and his threat list drive every firing).";
        switch (mechanic)
        {
            case TestMechanic::Breath:
                _breathAt = _now;
                break;
            case TestMechanic::Flame:
                _flameAt = _now;
                break;
            case TestMechanic::Lucid:
                _lucidAt = _now;
                break;
            case TestMechanic::Slumber:
                if (_shellUp)
                    return "Eternal Slumber is already up.";
                StartSlumber();
                break;
            case TestMechanic::Rocks:
                if (!_dream.Count())
                    return "Nobody dreams.";
                _rocksAt = _now;
                break;
            case TestMechanic::Wake:
                if (!_dream.Count())
                    return "Nobody dreams.";
                _dream.WakeAll(me, DreamWake::Script);
                break;
        }
        return {};
    }

    bool HeroicNumbers() const { return _heroic; }

    std::string TestState()
    {
        Creature* morphaz = Morphaz();
        boss_morphaz_rework* m = MorphazAI(morphaz);
        uint64 const nextLucid = _lucidAt == kNever || _lucidAt < _now ? 0 : (_lucidAt - _now) / 1000;
        uint64 const slumberLeft = _slumberEndAt == kNever || _slumberEndAt < _now ? 0 : _slumberEndAt - _now;
        return Acore::StringFormat("t={}s heroic={} pool={}/{} ({:.1f}%) morphaz={} dreaming={} awake-present={} "
            "nobody-awake={} shell={}/{} slumber-left={}ms fires={} fury={} heals={} bar={} morphaz-bar={} "
            "next-lucid={}s", _now / 1000, _heroic ? 1 : 0, _pool.Current(), _pool.Max(), _pool.Pct(),
            morphaz ? (morphaz->IsAlive() ? "alive" : "dead") : "-", _dream.Count(),
            DungeonKit::CountSides(me, Tune::kLucidRangeYd).awake, _nobodyAwake ? 1 : 0, _shellLeft, _shellMax,
            slumberLeft, LiveFires(), _fury, _heals, _bars.Name(), m ? m->BarName() : "-", nextLucid);
    }

private:
    struct Fire
    {
        FireSpot spot;
        uint32 circle = 0;
        ObjectGuid stalker;
        bool lit = false;
    };

    static DungeonKit::SharedHealthPoolSpec PoolSpec()
    {
        DungeonKit::SharedHealthPoolSpec spec;     // maxHealth 0: the first member's max at Engage (the pool's size)
        spec.dungeon = kLogDungeon;
        spec.boss = kKey;
        return spec;
    }

    void Log(char const* what, std::string const& detail) const
    {
        LogFiring(me, kKey, what, uint32(_now), detail);
    }

    Creature* Morphaz() const
    {
        return instance ? instance->GetCreature(kGuidBossBase + SLOT_MORPHAZ) : nullptr;
    }

    static boss_morphaz_rework* MorphazAI(Creature* morphaz)
    {
        if (!morphaz || !morphaz->IsAIEnabled)
            return nullptr;
        return dynamic_cast<boss_morphaz_rework*>(morphaz->AI());
    }

    float Grown(float pct) const
    {
        return FuryPct(pct, _fury);
    }

    // Present players (in the world, on the map, alive, no GM) within the hall's reach of Hazzas, both worlds.
    std::vector<Player*> FightPlayers() const
    {
        std::vector<Player*> out;
        for (MapReference const& ref : me->GetMap()->GetPlayers())
        {
            Player* p = ref.GetSource();
            if (p && DungeonKit::IsPresent(me, p) && me->GetExactDist2d(p) <= Tune::kLucidRangeYd)
                out.push_back(p);
        }
        return out;
    }

    GuidSet PresentDreamers() const
    {
        GuidSet out;
        for (ObjectGuid const& guid : _dream.Dreamers())
            if (Player* p = ObjectAccessor::GetPlayer(*me, guid))
                if (DungeonKit::IsPresent(me, p))
                    out.insert(guid);
        return out;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The dream (KT-WC's DreamWorld, KT-ST's stand-ins)
    // ----------------------------------------------------------------------------------------------------------------
    void ArmDream()
    {
        DungeonKit::DreamSpec spec;
        spec.aura = SPELL_DREAMING;
        spec.overlay = SPELL_DREAM_OVERLAY;
        spec.overlays = { SPELL_DREAM_OVERLAY };
        spec.phaseMask = DungeonKit::kDreamPhase;
        spec.limit = Ms(Tune::kDreamMs);
        spec.wakeLook = SPELL_DREAM_WAKE;
        // Queued: counted on this tick's drain, never inside the kit's own loop.
        spec.onWake = [this](Player* /*player*/, ObjectGuid guid, DreamWake why)
        {
            _wakes.emplace_back(guid, why);
        };
        spec.dungeon = kLogDungeon;
        spec.boss = kKey;
        _dream.Arm(me, std::move(spec));

        DungeonKit::StandInSpec standIn;
        standIn.entry = NPC_SLEEPING_DREAMER;
        standIn.humansOnly = true;          // S:919: bots never wake a dreamer
        standIn.wakeAs = DreamWake::Job;    // a clean wake: the wake look plays
        standIn.onWake = [this](Creature* /*owner*/, Player* waker, ObjectGuid /*dreamer*/)
        {
            ++_wakeUps;
            Log("wake-up", Acore::StringFormat("by={} wake-ups={} tag={}", waker ? waker->GetName() : "-", _wakeUps,
                uint32(TAG_FURY_WAKE)));
        };
        standIn.dungeon = kLogDungeon;
        standIn.boss = kKey;
        _standIns.Start(me, std::move(standIn));
    }

    void DrainWakes()
    {
        std::vector<std::pair<ObjectGuid, DreamWake>> const wakes = std::move(_wakes);
        _wakes.clear();
        for (auto const& wake : wakes)
            if (wake.second == DreamWake::Timer)
                ++_timerWakes;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Corrupted Breath (P9): the Frontal, and the tank's hit at its end
    // ----------------------------------------------------------------------------------------------------------------
    void StartBreath()
    {
        Unit* victim = me->GetVictim();
        if (!victim)
        {
            _breathAt = _now + Tune::kRetryMs;
            return;
        }
        me->SetFacingToObject(victim);
        if (_bars.Start(me, victim, kBreathBar) != DungeonKit::BarStart::Started)
        {
            _breathAt = _now + DungeonKit::BarLatch::RetryMs(kBreathBar);
            return;
        }
        _breathAt = NextDue(_breathAt, _now, Tune::kBreathEveryMs);
        float const pct = Grown(Tune::kBreathPct(_heroic));
        MechanicRef cone = Mechanic::Cone(me, me, Tune::kBreathArcDeg, Tune::kBreathLengthYd, Ms(Tune::kBreathCastMs),
            BossMechanics::TankExempt::Yes);
        cone.Damage(pct).TankDamage(pct).School(SPELL_SCHOOL_NATURE).Spell(SPELL_CORRUPTED_BREATH_HIT).Weakened()
            .Within(_bounds).Tag(TAG_CORRUPTED_BREATH);
        DungeonKit::ApplySide(cone, DreamSide::Awake, SPELL_DREAMING);
        _breathTank = victim->GetGUID();
        _breathTankPct = pct;
        _breathHitAt = _now + Tune::kBreathCastMs;
        ++_breaths;
        Log("corrupted-breath", Acore::StringFormat("n={} tank={} pct={:.0f} arc={:.0f} length={:.0f} tag={}",
            _breaths, victim->GetName(), pct, Tune::kBreathArcDeg, Tune::kBreathLengthYd,
            uint32(TAG_CORRUPTED_BREATH)));
    }

    // The Frontal skips the tank (TankExempt); the tank still in front at its end takes the tank row's percent.
    void BreathTankHit()
    {
        _breathHitAt = kNever;
        Unit* tank = ObjectAccessor::GetUnit(*me, _breathTank);
        _breathTank.Clear();
        if (!tank || !tank->IsAlive() || DungeonKit::SideOf(tank) != DreamSide::Awake)
            return;
        float const arc = Tune::kBreathArcDeg * float(M_PI) / 180.f;
        bool const inFront = me->HasInArc(arc, tank, tank->GetCombatReach())
            && me->GetExactDist2d(tank) <= Tune::kBreathLengthYd + me->GetCombatReach() + tank->GetCombatReach();
        if (!inFront)
        {
            Log("corrupted-breath-tank", Acore::StringFormat("tank={} out of the front", tank->GetName()));
            return;
        }
        int32 const damage = int32(DungeonKit::RefFlatOn(me, tank, _breathTankPct));
        me->CastCustomSpell(SPELL_CORRUPTED_BREATH_TANK, SPELLVALUE_BASE_POINT0, damage, tank, TRIGGERED_FULL_MASK);
        Log("corrupted-breath-tank", Acore::StringFormat("tank={} pct={:.0f} damage={}", tank->GetName(),
            _breathTankPct, damage));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Animate Flame (P1): the burst under a random awake player, then the fire (one ZoneSet)
    // ----------------------------------------------------------------------------------------------------------------
    void CastFlame()
    {
        _flameAt = NextDue(_flameAt, _now, Tune::kFlameEveryMs);
        DungeonKit::PickRule rule = RandomPlayerRule(Tune::kLucidRangeYd);    // rule 16: the tank included
        DungeonKit::ExcludeGuids(rule, _dream.Dreamers());
        Player* target = DungeonKit::PickPlayer(me, rule);
        if (!target)
        {
            Log("animate-flame-skipped", "no awake player");
            return;
        }
        Position const at = target->GetPosition();
        float const pct = Grown(Tune::kFlamePct(_heroic));
        MechanicRef burst = Mechanic::Circle(me, at, Tune::kFlameRadiusYd, Ms(Tune::kFlameWarnMs));
        burst.Damage(pct).TankDamage(pct).School(SPELL_SCHOOL_FIRE).Spell(SPELL_ANIMATE_FLAME_HIT).Weakened()
            .Within(_bounds).Tag(TAG_ANIMATE_FLAME);
        DungeonKit::ApplySide(burst, DreamSide::Awake, SPELL_DREAMING);

        Fire fire;
        fire.spot = { at.GetPositionX(), at.GetPositionY(), at.GetPositionZ(), _now + Tune::kFlameWarnMs,
            _now + Tune::kFlameWarnMs + Tune::kFireLifeMs };
        if (_fireSet)
            fire.circle = Mechanic::ZoneSetAdd(me, _fireSet, at, Tune::kFlameRadiusYd, Ms(Tune::kFlameWarnMs),
                Ms(Tune::kFireLifeMs));
        if (Creature* stalker = me->SummonCreature(NPC_ANIMATE_FLAME, at, TEMPSUMMON_TIMED_DESPAWN,
            Tune::kFlameWarnMs + Tune::kFireLifeMs))
            fire.stalker = stalker->GetGUID();
        _fires.push_back(fire);
        ++_flames;
        Log("animate-flame", Acore::StringFormat("n={} on={} at=({:.1f}, {:.1f}, {:.1f}) pct={:.0f} circle={} "
            "fires={} tag={}", _flames, target->GetName(), at.GetPositionX(), at.GetPositionY(), at.GetPositionZ(),
            pct, fire.circle, _fires.size(), uint32(TAG_ANIMATE_FLAME)));
    }

    // The fire's look on its stalker from the landing; spent fires leave the list (their stalkers despawn on time).
    void UpdateFires()
    {
        for (Fire& f : _fires)
        {
            if (f.lit || _now < f.spot.fromMs)
                continue;
            f.lit = true;
            if (Creature* stalker = ObjectAccessor::GetCreature(*me, f.stalker))
                stalker->CastSpell(stalker, SPELL_ANIMATE_FLAME_LOOK, true);
        }
        std::erase_if(_fires, [this](Fire const& f) { return _now >= f.spot.untilMs; });
    }

    uint32 LiveFires() const
    {
        uint32 n = 0;
        for (Fire const& f : _fires)
            if (FireLive(f.spot, _now))
                ++n;
        return n;
    }

    bool InAnyFire(Player const* p) const
    {
        for (Fire const& f : _fires)
            if (InFire(f.spot, _now, p->GetPositionX(), p->GetPositionY(), p->GetPositionZ()))
                return true;
        return false;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Lucid Dreaming (P2, P13): the bar, the tank and healer's Soak on the fire nearest Hazzas, the landing
    // ----------------------------------------------------------------------------------------------------------------
    void StartLucid()
    {
        if (_bars.Start(me, me, kLucidBar) != DungeonKit::BarStart::Started)
        {
            _lucidAt = _now + DungeonKit::BarLatch::RetryMs(kLucidBar);
            return;
        }
        _lucidAt = NextDue(_lucidAt, _now, Tune::kLucidEveryMs);
        ++_lucids;
        Say(me, TEXT_HAZZAS_LUCID);
        Say(me, TEXT_HAZZAS_LUCID_EMOTE);
        Fire const* fire = NearestFireAt(_now + Tune::kLucidCastMs);
        if (fire)
        {
            Position const at = DungeonKit::ToPosition({ fire->spot.x, fire->spot.y }, fire->spot.z);
            MechanicRef soak = Mechanic::Soak(me, at, Tune::kFlameRadiusYd, Tune::kLucidSoakCount,
                Ms(Tune::kLucidCastMs));
            BossMechanics::Eligibility who;
            who.roles = BossMechanics::Role::Tank | BossMechanics::Role::Healer;
            DungeonKit::ApplySide(soak, DreamSide::Awake, SPELL_DREAMING, DungeonKit::kDreamPhase, std::move(who));
            soak.ClaimWindow(Ms(Tune::kLucidLeadMs), Ms(Tune::kLucidStayMs))
                .MissedSoak(BossMechanics::MissedSoakMode::Never).Color(BossMechanics::Color::Green)
                .Within(_bounds).Tag(TAG_LUCID_SOAK);
            if (_fireSet)
                soak.LiftForClaimer(_fireSet);      // rule 88: the fire is the shelter, paid by its ticks
            _soak = soak.Handle();
        }
        Log("lucid-dreaming", Acore::StringFormat("n={} bar={}ms soak={} fire=({:.1f}, {:.1f}) fires={} tag={}",
            _lucids, Tune::kLucidCastMs, _soak.IsValid() ? 1 : 0, fire ? fire->spot.x : 0.f, fire ? fire->spot.y : 0.f,
            LiveFires(), uint32(TAG_LUCID_SOAK)));
    }

    Fire const* NearestFireAt(uint64 atMs) const
    {
        Fire const* best = nullptr;
        float bestDist = 0.f;
        for (Fire const& f : _fires)
        {
            if (!FireLive(f.spot, atMs))
                continue;
            float const d = me->GetExactDist2d(f.spot.x, f.spot.y);
            if (!best || d < bestDist)
            {
                best = &f;
                bestDist = d;
            }
        }
        return best;
    }

    void CancelSoak()
    {
        if (_soak)
            Mechanic::Cancel(me, _soak);
        _soak = {};
    }

    // Everyone present not in a live fire dreams 15 s (a stand-in in the waking world); the others get On Fire!!.
    // Then Morphaz's Slumber starts (with or without dreamers: the lazy play's unopposed heal).
    void LandLucid()
    {
        CancelSoak();
        Creature* morphaz = Morphaz();
        uint32 awake = 0;
        uint32 entered = 0;
        std::string sleepers;
        for (Player* p : FightPlayers())
        {
            if (_dream.IsDreaming(p))
                continue;
            if (InAnyFire(p))
            {
                me->AddAura(SPELL_ON_FIRE, p);
                ++awake;
                continue;
            }
            DungeonKit::DreamEnter const result = _dream.Enter(me, p, Ms(Tune::kDreamMs));
            if (result != DungeonKit::DreamEnter::Entered)
            {
                Log("dream-refused", Acore::StringFormat("on={} why={}", p->GetName(),
                    DungeonKit::DreamEnterName(result)));
                continue;
            }
            _standIns.Add(me, p);
            // GA-M3: the dreamer engages the dream body, so a bot's attackers hold Morphaz (he is passive and enters
            // combat only when hit; the WC Cobrahn precedent). A waking bot drops him again (the phase filter).
            if (morphaz && morphaz->IsAlive())
                morphaz->EngageWithTarget(p);
            ++entered;
            sleepers += Acore::StringFormat("{}{}", sleepers.empty() ? "" : ",", p->GetName());
        }
        _onFireTotal += awake;
        _dreamersTotal += entered;
        if (entered && _rocksAt == kNever)
            _rocksAt = _now + Tune::kRocksFirstMs;
        Log("lucid-land", Acore::StringFormat("n={} on-fire={} dreamers={} [{}] dream={}ms", _lucids, awake, entered,
            sleepers, Tune::kDreamMs));
        StartSlumber();
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Eternal Slumber: the shell, the bar on Morphaz, the burst on Hazzas's clock
    // ----------------------------------------------------------------------------------------------------------------
    void StartSlumber()
    {
        Creature* morphaz = Morphaz();
        boss_morphaz_rework* ai = MorphazAI(morphaz);
        if (!ai || !morphaz->IsAlive())
        {
            Log("slumber-skipped", "no living Morphaz");
            return;
        }
        _shellMax = _shellLeft = Tune::kShell(_heroic);
        _shellUp = true;
        _shellBroke = false;
        _slumberStartAt = _now;
        _slumberEndAt = _now + Tune::kSlumberCastMs;
        ++_slumbers;
        DungeonKit::BarStart const bar = ai->BeginSlumber();
        Log("eternal-slumber", Acore::StringFormat("n={} shell={} bar={} ends-in={}ms dreamers={} tag={}", _slumbers,
            _shellMax, bar == DungeonKit::BarStart::Started ? "started" : "refused", Tune::kSlumberCastMs,
            _dream.Count(), uint32(TAG_SHELL)));
    }

    void UpdateShell()
    {
        if (!_shellUp)
            return;
        boss_morphaz_rework* ai = MorphazAI(Morphaz());
        if (_shellBroke)
        {
            _shellUp = false;
            _shellBroke = false;
            _slumberEndAt = kNever;
            ++_shellsBroken;
            uint64 const took = _now - _slumberStartAt;
            if (!_bestBreakMs || took < _bestBreakMs)
                _bestBreakMs = took;
            if (ai)
                ai->EndSlumber(true);
            Log("shell-broken", Acore::StringFormat("n={} in={}ms shell={} dreamers={} tag={}", _shellsBroken, took,
                _shellMax, _dream.Count(), uint32(TAG_SHELL)));
            return;
        }
        if (_now < _slumberEndAt)
            return;
        _shellUp = false;
        _slumberEndAt = kNever;
        if (ai)
            ai->EndSlumber(false);
        Burst();
    }

    // The shell stood to the bar's end: normal 50% to each dreamer, heroic 40% grown by Fury to everyone in both
    // worlds; the dreamers wake; the pool heals 5% (normal 3 times at most).
    void Burst()
    {
        ++_bursts;
        float const pct = SlumberBurstPct(_heroic, _fury);
        GuidSet targets;
        if (_heroic)
        {
            for (Player* p : FightPlayers())
                targets.insert(p->GetGUID());
        }
        else
            targets = PresentDreamers();
        if (!targets.empty())
        {
            DungeonKit::BothWorldsHitSpec spec;
            spec.pct = pct;
            spec.school = SPELL_SCHOOL_NATURE;
            spec.spellId = SPELL_SLUMBER_BURST;
            spec.tag = TAG_SLUMBER_BURST;
            spec.dreamingAura = SPELL_DREAMING;
            DungeonKit::HitBothWorlds(me, targets, spec);
        }
        uint32 healed = 0;
        if (SlumberHeals(_heroic, _heals))
        {
            healed = _pool.RestorePct(me, Tune::kHealPct);
            ++_heals;
        }
        uint32 const dreamers = uint32(_dream.Count());
        if (Tune::kBurstWakes(_heroic) && dreamers)
            _dream.WakeAll(me, DreamWake::WakeAll);
        Log("slumber-burst", Acore::StringFormat("n={} pct={:.0f} fury={} hit={} woke={} healed={} heals={} cap={} "
            "tag={}", _bursts, pct, _fury, targets.size(), dreamers, healed, _heals, Tune::kHealCap(_heroic),
            uint32(TAG_SLUMBER_BURST)));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The dream's side: Falling Rocks, and the breath on the sleepers while nobody is awake
    // ----------------------------------------------------------------------------------------------------------------
    void UpdateDreamSide()
    {
        if (!_dream.Count())
        {
            _rocksAt = kNever;
            if (_nobodyAwake)
                Log("nobody-awake-end", Acore::StringFormat("ticks={} tag={}", _sleeperTicks,
                    uint32(TAG_NOBODY_AWAKE)));
            _nobodyAwake = false;
            _sleeperAt = kNever;
            return;
        }
        if (_rocksAt == kNever)
            _rocksAt = _now + Tune::kRocksFirstMs;
        else if (_now >= _rocksAt)
        {
            _rocksAt = NextDue(_rocksAt, _now, Tune::kRocksEveryMs);
            DropRock();
        }

        bool const nobody = DungeonKit::NobodyAwake(DungeonKit::CountSides(me, Tune::kLucidRangeYd));
        if (nobody && !_nobodyAwake)
        {
            _nobodyAwake = true;
            _sleeperAt = _now + Tune::kSleeperEveryMs;
            Log("nobody-awake", Acore::StringFormat("dreamers={} tag={}", _dream.Count(), uint32(TAG_NOBODY_AWAKE)));
        }
        else if (!nobody && _nobodyAwake)
        {
            _nobodyAwake = false;
            _sleeperAt = kNever;
            Log("nobody-awake-end", Acore::StringFormat("ticks={} tag={}", _sleeperTicks, uint32(TAG_NOBODY_AWAKE)));
        }
        if (_nobodyAwake && _now >= _sleeperAt)
        {
            _sleeperAt = NextDue(_sleeperAt, _now, Tune::kSleeperEveryMs);
            SleeperBreath();
        }
    }

    void DropRock()
    {
        GuidSet const dreamers = PresentDreamers();
        if (dreamers.empty())
            return;
        auto it = dreamers.begin();
        std::advance(it, urand(0, uint32(dreamers.size()) - 1));
        Player* p = ObjectAccessor::GetPlayer(*me, *it);
        if (!p)
            return;
        float const pct = Grown(Tune::kRocksPct(_heroic));
        Position const at = p->GetPosition();
        MechanicRef rock = Mechanic::Circle(me, at, Tune::kRocksRadiusYd, Ms(Tune::kRocksWarnMs));
        rock.Damage(pct).TankDamage(pct).School(SPELL_SCHOOL_NORMAL).Spell(SPELL_FALLING_ROCKS).Weakened()
            .Within(_bounds).Tag(TAG_FALLING_ROCKS);
        DungeonKit::ApplySide(rock, DreamSide::Dream, SPELL_DREAMING);     // rule 78: drawn and landing in the dream
        ++_rocks;
        Log("falling-rocks", Acore::StringFormat("n={} on={} pct={:.0f} dreamers={} tag={}", _rocks, p->GetName(), pct,
            dreamers.size(), uint32(TAG_FALLING_ROCKS)));
    }

    void SleeperBreath()
    {
        GuidSet const dreamers = PresentDreamers();
        if (dreamers.empty())
            return;
        float const pct = Grown(Tune::kSleeperPct);
        DungeonKit::BothWorldsHitSpec spec;
        spec.pct = pct;
        spec.school = SPELL_SCHOOL_NATURE;
        spec.spellId = SPELL_SLEEPER_BREATH;
        spec.tag = TAG_SLEEPER_BREATH;
        spec.dreamingAura = SPELL_DREAMING;
        DungeonKit::HitBothWorlds(me, dreamers, spec);
        ++_sleeperTicks;
        Log("sleeper-breath", Acore::StringFormat("n={} pct={:.0f} dreamers={} tag={}", _sleeperTicks, pct,
            dreamers.size(), uint32(TAG_SLEEPER_BREATH)));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Nightmare's Fury (heroic, P7): a stack on both every 10 s; the registry hits grow through FuryPct (rule 148)
    // ----------------------------------------------------------------------------------------------------------------
    void UpdateFury()
    {
        uint32 const want = FuryStacksAt(_heroic, _now);
        if (want <= _fury)
            return;
        _fury = want;
        std::array<Creature*, 2> const drakes{ { me, Morphaz() } };
        for (Creature* drake : drakes)
        {
            if (!drake || !drake->IsAlive())
                continue;
            uint32 const has = DungeonKit::Stacks(drake, SPELL_NIGHTMARES_FURY);
            if (want > has)
                DungeonKit::AddStacks(drake, SPELL_NIGHTMARES_FURY, int32(want - has), drake, Tune::kFuryCeiling);
        }
        Log("nightmares-fury", Acore::StringFormat("stacks={} bonus={:.0f}% tag={}", _fury,
            StackBonusPct(_fury, Tune::kFuryPct), uint32(TAG_FURY_WAKE)));
        if (_fury >= Tune::kFuryCeiling && !_furyCeilingLogged)
        {
            _furyCeilingLogged = true;
            Log("nightmares-fury-ceiling", Acore::StringFormat("held at {} stacks (CumulativeAura)", _fury));
        }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Bars
    // ----------------------------------------------------------------------------------------------------------------
    void OnBarEnded(DungeonKit::BarResult const& r)
    {
        switch (r.tag)
        {
            case BAR_LUCID:
                if (r.Landed())
                {
                    if (_live)
                        LandLucid();
                    return;
                }
                CancelSoak();
                if (_live && r.end != DungeonKit::BarEnd::Died)
                    _lucidAt = _now + (r.retryMs ? r.retryMs : Tune::kRetryMs);     // it must land
                Log("lucid-lost", Acore::StringFormat("end={} retry={}ms", uint32(r.end), r.retryMs));
                return;
            case BAR_BREATH:
                if (!r.Landed())
                    Log("breath-bar", Acore::StringFormat("end={} (the Frontal still lands)", uint32(r.end)));
                return;
            default:
                return;
        }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Bots and the end of the fight
    // ----------------------------------------------------------------------------------------------------------------
    // No interrupts, no dispels (boss data). In the dream Morphaz is the dreamers' kill target (the shell first): the
    // DPS's entry, as Wailing Caverns' Dream Serpent; awake, nobody reaches him.
    void Describe()
    {
        BossMechanics::Descriptor d;
        d.targets.emplace_back(uint32(NPC_MORPHAZ), int8(0), BossMechanics::Who::Dps);
        Mechanic::Describe(me, std::move(d));
    }

    // Rule 156: one line of the fight's counters.
    void Summary(char const* how)
    {
        LogSummary(me, kKey, Acore::StringFormat("end={} t={}s heroic={} pool={:.1f}% breaths={} flames={} lucids={} "
            "dreamers={} on-fire={} wake-ups={} timer-wakes={} slumbers={} shells-broken={} best-break={}ms "
            "absorbed={} bursts={} heals={} rocks={} sleeper-ticks={} fury={}", how, _now / 1000, _heroic ? 1 : 0,
            _pool.Pct(), _breaths, _flames, _lucids, _dreamersTotal, _onFireTotal, _wakeUps, _timerWakes, _slumbers,
            _shellsBroken, _bestBreakMs, _shellAbsorbed, _bursts, _heals, _rocks, _sleeperTicks, _fury));
    }

    // RB-1: every flag, shape, unit, bar, aura and clock of a pull in one place (reset, evade, death, a new pull).
    // The stand-ins go before the dream's release (KT-ST); Morphaz is released unless the pool killed him. The pool
    // is left alone at the owner's death (its own death tick is running).
    void Cleanup(DreamWake why)
    {
        _live = false;
        _standIns.Clear(me);
        if (_dream.Armed())
            _dream.ReleaseAll(me, why);
        if (me->IsAlive())
            _bars.Cancel(me);
        _bars.Reset();
        CancelSoak();
        if (_fireSet)
            Mechanic::Cancel(me, _fireSet);
        _fireSet = {};
        if (me->IsInWorld())
            for (Fire const& f : _fires)
                if (Creature* stalker = ObjectAccessor::GetCreature(*me, f.stalker))
                    stalker->DespawnOrUnsummon();
        _fires.clear();
        _wakes.clear();
        me->RemoveAurasDueToSpell(SPELL_NIGHTMARES_FURY);
        if (me->IsInWorld())        // GA-n5: On Fire!!, the awake marker (inert, but it is the pull's)
            for (MapReference const& ref : me->GetMap()->GetPlayers())
                if (Player* p = ref.GetSource())
                    p->RemoveAurasDueToSpell(SPELL_ON_FIRE, me->GetGUID());
        if (me->IsInWorld())
            if (boss_morphaz_rework* ai = MorphazAI(Morphaz()))
                ai->EndPair();
        if (why != DreamWake::OwnerDied)
            _pool.Reset();
        _arena.Reset();
        _now = 0;
        _breathAt = _flameAt = _lucidAt = _rocksAt = _sleeperAt = _slumberEndAt = _breathHitAt = kNever;
        _slumberStartAt = 0;
        _breathTank.Clear();
        _breathTankPct = 0.f;
        _shellLeft = _shellMax = _shellAbsorbed = 0;
        _shellUp = _shellBroke = _nobodyAwake = _furyCeilingLogged = false;
        _fury = _heals = 0;
        _breaths = _flames = _lucids = _dreamersTotal = _onFireTotal = _wakeUps = _timerWakes = 0;
        _slumbers = _shellsBroken = _bursts = _rocks = _sleeperTicks = 0;
        _bestBreakMs = 0;
    }

    DungeonKit::ArenaGuard _arena;
    DungeonKit::BarLatch _bars;
    BossMechanics::SpotBounds const _bounds;
    DungeonKit::SharedHealthPool _pool;
    DungeonKit::DreamWorld _dream;
    DungeonKit::DreamStandIns _standIns;
    MechanicHandle _fireSet;
    MechanicHandle _soak;
    std::vector<Fire> _fires;
    std::vector<std::pair<ObjectGuid, DreamWake>> _wakes;   // the kit's onWake, drained each tick
    ObjectGuid _breathTank;
    float _breathTankPct = 0.f;
    uint64 _now = 0;                        // ms since the pull: every timer of the fight
    uint64 _breathAt = kNever;
    uint64 _breathHitAt = kNever;
    uint64 _flameAt = kNever;
    uint64 _lucidAt = kNever;
    uint64 _rocksAt = kNever;
    uint64 _sleeperAt = kNever;
    uint64 _slumberStartAt = 0;
    uint64 _slumberEndAt = kNever;
    uint64 _bestBreakMs = 0;
    uint32 _shellLeft = 0;
    uint32 _shellMax = 0;
    uint32 _shellAbsorbed = 0;
    uint32 _fury = 0;
    uint32 _heals = 0;
    uint32 _breaths = 0;
    uint32 _flames = 0;
    uint32 _lucids = 0;
    uint32 _dreamersTotal = 0;
    uint32 _onFireTotal = 0;
    uint32 _wakeUps = 0;
    uint32 _timerWakes = 0;
    uint32 _slumbers = 0;
    uint32 _shellsBroken = 0;
    uint32 _bursts = 0;
    uint32 _rocks = 0;
    uint32 _sleeperTicks = 0;
    bool _heroic = false;
    bool _live = false;                     // the pull ran and the fight is on
    bool _shellUp = false;
    bool _shellBroke = false;               // set by a hit on Morphaz, handled on Hazzas's tick
    bool _nobodyAwake = false;
    bool _furyCeilingLogged = false;
};

// ---------------------------------------------------------------------------------------------------------------------
// Morphaz's hooks into Hazzas's fight
// ---------------------------------------------------------------------------------------------------------------------
namespace
{
    boss_hazzas_rework* HazzasOf(Creature* any)
    {
        InstanceScript* instance = any ? any->GetInstanceScript() : nullptr;
        Creature* hazzas = instance ? instance->GetCreature(kGuidBossBase + SLOT_HAZZAS) : nullptr;
        if (!hazzas || !hazzas->IsAIEnabled)
            return nullptr;
        return dynamic_cast<boss_hazzas_rework*>(hazzas->AI());
    }

    bool PairLive(Creature* any)
    {
        boss_hazzas_rework* ai = HazzasOf(any);
        return ai && ai->Live();
    }

    uint32 PairClockMs(Creature* any)
    {
        boss_hazzas_rework* ai = HazzasOf(any);
        return ai ? uint32(ai->ClockMs()) : 0;
    }

    void MorphazTick(Creature* morphaz)
    {
        if (boss_hazzas_rework* ai = HazzasOf(morphaz))
            ai->MorphazUpdate(morphaz);
    }

    void MorphazDamage(Creature* morphaz, Unit* attacker, uint32& damage, DamageEffectType type)
    {
        if (boss_hazzas_rework* ai = HazzasOf(morphaz))
            ai->MorphazHit(morphaz, attacker, damage, type);
    }

    void MorphazHeal(Creature* morphaz, Unit* healer, uint32& heal)
    {
        if (boss_hazzas_rework* ai = HazzasOf(morphaz))
            ai->MorphazHealed(morphaz, healer, heal);
    }

    // A pull that starts on the dream body (a GM): Hazzas takes the attacker, so the pair's fight starts.
    void MorphazEngaged(Creature* morphaz, Unit* who)
    {
        InstanceScript* instance = morphaz->GetInstanceScript();
        Creature* hazzas = instance ? instance->GetCreature(kGuidBossBase + SLOT_HAZZAS) : nullptr;
        if (!hazzas || !hazzas->IsAlive() || hazzas->IsEngaged() || !who || !hazzas->IsAIEnabled)
            return;
        LogFiring(morphaz, kKey, "morphaz-pull", 0, Acore::StringFormat("who={} (Hazzas takes it)", who->GetName()));
        hazzas->AI()->AttackStart(who);
    }

    void MorphazBarEnded(Creature* morphaz, DungeonKit::BarResult const& r)
    {
        if (boss_hazzas_rework* ai = HazzasOf(morphaz))
            ai->MorphazBar(r);
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// `.dbtest sunk pair <subcommand>`
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    boss_hazzas_rework* FindHazzasAI(ChatHandler* handler)
    {
        Creature* boss = SunkenTempleTest::FindBoss(handler, MorphazHazzas::kEntryHazzas);
        if (!boss)
            return nullptr;
        auto* ai = boss->IsAIEnabled ? dynamic_cast<boss_hazzas_rework*>(boss->AI()) : nullptr;
        if (!ai)
            handler->SendErrorMessage("{}", "Hazzas is not running boss_hazzas_rework (check the ScriptName).");
        return ai;
    }

    bool FireTest(ChatHandler* handler, boss_hazzas_rework::TestMechanic mechanic, char const* what)
    {
        boss_hazzas_rework* ai = FindHazzasAI(handler);
        if (!ai)
            return false;
        std::string const error = ai->TestFire(mechanic);
        if (!error.empty())
        {
            handler->SendErrorMessage("{}", error);
            return false;
        }
        handler->PSendSysMessage("pair: {} fired ({}).", what, ai->HeroicNumbers() ? "heroic numbers"
            : "normal numbers");
        return true;
    }

    bool HandleInfo(ChatHandler* handler)
    {
        bool const morphaz = SunkenTempleTest::ShowBossInfo(handler, MorphazHazzas::kEntryMorphaz, SLOT_MORPHAZ);
        bool const hazzas = SunkenTempleTest::ShowBossInfo(handler, MorphazHazzas::kEntryHazzas, SLOT_HAZZAS);
        return morphaz || hazzas;
    }

    bool HandleState(ChatHandler* handler)
    {
        boss_hazzas_rework* ai = FindHazzasAI(handler);
        if (!ai)
            return false;
        handler->PSendSysMessage("pair: {}", ai->TestState());
        return true;
    }

    bool HandleBreath(ChatHandler* handler)
    {
        return FireTest(handler, boss_hazzas_rework::TestMechanic::Breath,
            "Corrupted Breath (its 2 s bar and Frontal)");
    }

    bool HandleFlame(ChatHandler* handler)
    {
        return FireTest(handler, boss_hazzas_rework::TestMechanic::Flame, "Animate Flame (a circle, then fire)");
    }

    bool HandleLucid(ChatHandler* handler)
    {
        return FireTest(handler, boss_hazzas_rework::TestMechanic::Lucid, "Lucid Dreaming (its 4 s bar; not in fire: "
            "the dream)");
    }

    bool HandleSlumber(ChatHandler* handler)
    {
        return FireTest(handler, boss_hazzas_rework::TestMechanic::Slumber, "Eternal Slumber (the shell and its bar)");
    }

    bool HandleRocks(ChatHandler* handler)
    {
        return FireTest(handler, boss_hazzas_rework::TestMechanic::Rocks, "Falling Rocks (on a random dreamer)");
    }

    bool HandleWake(ChatHandler* handler)
    {
        return FireTest(handler, boss_hazzas_rework::TestMechanic::Wake, "a wake of every dreamer");
    }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info",    HandleInfo,    SEC_GAMEMASTER, Console::No },
            { "state",   HandleState,   SEC_GAMEMASTER, Console::No },
            { "breath",  HandleBreath,  SEC_GAMEMASTER, Console::No },
            { "flame",   HandleFlame,   SEC_GAMEMASTER, Console::No },
            { "lucid",   HandleLucid,   SEC_GAMEMASTER, Console::No },
            { "slumber", HandleSlumber, SEC_GAMEMASTER, Console::No },
            { "rocks",   HandleRocks,   SEC_GAMEMASTER, Console::No },
            { "wake",    HandleWake,    SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_morphaz_hazzas_rework()
{
    DungeonKit::AddSC_dungeon_kit_dream();     // idempotent: the dream's sweeps (Wailing Caverns calls it too)
    RegisterDungeonReworkCreatureAI(boss_morphaz_rework, SunkenTempleRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(boss_hazzas_rework, SunkenTempleRework::kInstanceScriptName);
    SunkenTempleTest::RegisterBoss(kKey, TestCommands());
}
