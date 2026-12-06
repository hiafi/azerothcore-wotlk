/*
 * mod-dungeon-bosses, Zul'Gurub D7: Gahz'ranka (boss_gahzranka_rework; creature 15114), The Tide (SPEC
 * docs/dungeons/zul-gurub-rework.md "## Gahz'ranka (optional)", GZ1-GZ13, rulings 114-116; HANDOFF section 3.7.7,
 * section 7 #15 A, Df-16, Df-36). Optional: Nat Pagle's lure summons him. No hard mode (ruling 4). The raid boss frame
 * (DungeonKit::RaidBossAI) owns the count, the health per player, the test knobs, the pull and kill lines, the loot
 * count and the one end order; this file runs his fight. Every number is GahzrankaLogic.h's.
 *
 *   the arena   section 7 #15 A: the north bank of the Hakkar bowl, x -11788 to -11706, y -1734 to -1645 (82 by 89),
 *               three bands of 27.3 yd from the water line (its north edge). He surfaces at the bank's water edge with
 *               a splash and waits on the bank (his home; Df-16: after a wipe he waits there for a free re-pull). He
 *               is bound to the rectangle (the arena guard: he never chases out of it, evades 3 s off it)
 *   GZ1 the tide  a 60 s cycle from the pull: band 1 floods at 20 s, band 2 at 25 s (H the back band at 35 s), the
 *               ebb at 45 s. Flooded ground slows 30% and Drenches. Drawn as blue lines (decoys: the bots read the dry
 *               ground's Strict bounds instead, so a heroic floe is dry for them)
 *   GZ2 Drenched  in water and 8 s after; nothing by itself. Cold on a Drenched player freezes them
 *   GZ3 Frozen  10 s, 5% a second (H no timer, 10%); a Magic dispel frees them, or the ice block round them dies
 *               (10,000 flat; H 15,000)
 *   GZ4 Massive Geyser  0, 20 and 40 s: 1 per 5 (H 1 per 4) random players in the arena; 2 s; a 5 yd circle, 30%
 *               (H 50%), thrown 20 yd toward the middle of the shore and Drenched; a 5 yd puddle at the spot
 *   GZ5 puddles  flooded ground; the ebb takes the two lower bands' (H every one); the back band's stay
 *   GZ6 Cold Snap  a 3 s bar at 40 s: every Drenched player in the room is Frozen, a dry one takes 15% (H 25%)
 *   GZ7 Frost Breath  10, 30 and 50 s on his tank: a 2 s bar, a 30 yd cone, 40% (H 60%), -50% speed 6 s, the
 *               Drenched in it Frozen; Frostbite on the tank (Frost damage taken +50%, 30 s): the other tank taunts
 *   GZ8 Slam    5 and 30 s (H 5 and 37): 20% (H 30%) to everyone and a 10 yd push away from him; no threat lost
 *   GZ9 the Deep  everything outside the rectangle: Riptide 10% a second, Drenched and slowed; after 5 s out there a
 *               player is brought back to him (the arena guard's near teleport, as Mandokir's Summon Player)
 *   GZ10 (H) ice floes  every Breath freezes its cone for 20 s; ice is dry ground; a geyser on it punches a puddle
 *   GZ11 (H)    after every ebb the low-water line stands 9 yd higher, no cap
 *   GZ12 (H) Undertow  at the ebb everyone standing in water is dragged 15 yd toward the lake
 *   GZ13        the hard enrage at 6:30: +300% damage done
 *
 * Bots: one Strict SpotBounds (TAG_DRY_GROUND) holds them on the dry ground as it will stand 3 s ahead (and on the
 * floes), shrunk by the push before a Slam; the geysers are circles, the puddles a ZoneSet, the Breath a Frontal; the
 * descriptor puts Frozen on the dispel list (urgent), the ice blocks on the kill list and Frostbite on the taunt swap;
 * on heroic the tank holds him 6 yd into the back band from 25 s so the 30 s Breath lays its floe down the shore.
 *
 * `.dbtest zg gahzranka <subcommand>` fires one mechanic now (the table at the end). The lure:
 * spell_zg_pagles_point_cast replaces the stock spell_pagles_point_cast on 24325 (wave 2's binding) and routes the
 * summon through
 * ZulGurubKit::SummonEncounter (S0's one summon path, which `.dbtest zg summon gahz` takes too, Df-36).
 *
 * Mirrored stock code (AGENTS.md credit rule): the lure's flow (the Mudskunk Lure object at Pagle's Pointe for 5 s, 2 s
 * after the cast, the splash on the fisher, the summon 5 s later) and Thrash 3417 on at the pull are
 * src/server/scripts/EasternKingdoms/ZulGurub/boss_gahzranka.cpp's behavior (git blame -w: UltraNix, Yehonal, Andrew,
 * Kargatum, Skjalf, bash, Winfidonarleyan, Eddy Vega, Kitzunu, killerwife, Maelthyr; AzerothCore), rewritten. Nothing
 * else is mirrored (his stock Slam's threat wipe and the Breath's mana burn are gone, ruling 16).
 */

#include "Chat.h"
#include "ChatCommand.h"
#include "Creature.h"
#include "CreatureScript.h"
#include "DungeonKit.h"
#include "DungeonKitArena.h"
#include "ArenaGuard.h"
#include "DungeonKitRaid.h"
#include "GahzrankaLogic.h"
#include "GameObject.h"
#include "InstanceScript.h"
#include "Log.h"
#include "Map.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "ScriptedCreature.h"
#include "SpellAuras.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include "ZulGurubKit.h"
#include "ZulGurubRework.h"
#include "ZulGurubTestCommand.h"
#include <algorithm>
#include <limits>
#include <memory>
#include <string>
#include <vector>

using namespace Acore::ChatCommands;
using namespace ZulGurubRework;
using namespace ZgGahzranka;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;

namespace
{
    uint32 constexpr kNever = std::numeric_limits<uint32>::max();

    // The raid's loot (WP L-2): max(1, floor(held / 5)) distinct items of this pool at OnKill, the Normal pool or the
    // Heroic pool (reference_loot_template; apps/dbc-tools/source/items/zul_gurub_loot.py).
    uint32 constexpr kLootListNormal = 1700914;
    uint32 constexpr kLootListHeroic = 1700915;

    uint32 constexpr kSurfacePointId = 1507;        // the surfacing jump's movement id
    uint32 constexpr kSurfaceTimeoutMs = 4000;      // a jump that never reports: he is put on the bank
    uint8 constexpr kSchoolFrost = 4;
    // The bars are named casts with InterruptFlags 0 started with the flag that skips the school lockout (the world
    // bosses' section 3.2.10 rule): a kick never stops them.
    TriggerCastFlags constexpr kBarCastFlags = TRIGGERED_IGNORE_GCD;
    // A registry shape that lives "for the fight" (cancelled at its end).
    Milliseconds constexpr kWholeFight{ 4 * 3600 * 1000 };

    Milliseconds Ms(uint32 ms)
    {
        return Milliseconds(ms);
    }

    std::string Until(uint32 at, uint32 now)
    {
        if (at == kNever)
            return "-";
        return at > now ? std::to_string((at - now) / 1000) + "s" : std::string("now");
    }

    char const* BeatName(Beat beat)
    {
        switch (beat)
        {
            case Beat::Geyser: return "geyser";
            case Beat::Slam: return "slam";
            case Beat::Breath: return "breath";
            case Beat::Flood1: return "flood1";
            case Beat::Flood2: return "flood2";
            case Beat::Flood3: return "flood3";
            case Beat::BreathSpot: return "breath-spot";
            case Beat::ColdSnap: return "cold-snap";
            case Beat::Ebb: return "ebb";
        }
        return "?";
    }

    char const* WetName(Wet wet)
    {
        switch (wet)
        {
            case Wet::Dry: return "dry";
            case Wet::Flood: return "flood";
            case Wet::Puddle: return "puddle";
            case Wet::Deep: return "deep";
        }
        return "?";
    }

    // The arena: the bank rectangle in the arena's z band (the guard's leash, the bots' outer bounds, every scripted
    // spot's check).
    DungeonKit::Arena BankArena()
    {
        return DungeonKit::Arena(DungeonKit::ArenaRegion::Polygon({ { kBackX, kEastY }, { kWaterLineX, kEastY },
            { kWaterLineX, kWestY }, { kBackX, kWestY } }, kArenaZMin, kArenaZMax));
    }

    BossMechanics::SpotBounds const& ArenaBounds()
    {
        static BossMechanics::SpotBounds const bounds = BossMechanics::SpotBounds().Rect(kBackX + 1.f, kEastY + 1.f,
            kWaterLineX - 1.f, kWestY - 1.f, kArenaZMin, kArenaZMax);
        return bounds;
    }

    Position At(Vec v, float z, float o = 0.f)
    {
        return Position(v.x, v.y, z, o);
    }

    Vec PlaneOf(WorldObject const* o)
    {
        return { o->GetPositionX(), o->GetPositionY() };
    }

    // What the registry's callbacks hand the update (RB-19: never act inside a resolve callback; guids only).
    struct HitQueue
    {
        uint32 fight = 0;
        std::vector<ObjectGuid> geyserHits;
        std::vector<ObjectGuid> breathHits;
    };

    struct PendingGeyser
    {
        Position at;
        uint32 landsAt = 0;
    };

    struct PuddleRec
    {
        Puddle puddle;
        float z = kFloorZ;
        uint32 circle = 0;          // the puddle ZoneSet circle
        ObjectGuid disc;
    };

    struct Floe
    {
        uint32 id = 0;
        Cone cone;
        float z = kFloorZ;
        uint32 endsMs = 0;
        MechanicHandle look;
        std::vector<ObjectGuid> discs;
    };

    struct FrozenRec
    {
        ObjectGuid player;
        ObjectGuid block;
        uint32 atMs = 0;
        char const* why = "";
    };

    // The bots' dry ground as last registered (re-registered on a change, RB-17).
    struct BoundsKey
    {
        Box box;
        std::vector<uint32> floes;

        bool operator==(BoundsKey const& o) const
        {
            return box.minX == o.box.minX && box.minY == o.box.minY && box.maxX == o.box.maxX
                && box.maxY == o.box.maxY && floes == o.floes;
        }
    };

    // Everything one fight owns (RB-1: reset as one value at the pull and at the end; nothing is saved, RB-2).
    struct FightState
    {
        // the cycle
        uint32 cycleStart = 0;
        std::size_t beatIndex = 0;
        uint32 cycles = 0;

        // the tide
        uint32 flooded = 0;                 // bands under water now
        uint32 ebbs = 0;
        float keptYd = 0.f;                 // (H) the kept strip
        std::vector<MechanicHandle> bands;  // the drawn bands (decoys)
        MechanicHandle keptLook;
        std::vector<MechanicHandle> deepLooks;

        // bars
        uint32 breathEndsAt = kNever;
        ObjectGuid breathTank;
        MechanicHandle breathCone;
        uint32 coldSnapEndsAt = kNever;

        // ground
        MechanicHandle puddleSet;
        std::vector<PuddleRec> puddles;
        std::vector<PendingGeyser> geysers;
        std::vector<Floe> floes;
        uint32 nextFloeId = 1;
        std::vector<FrozenRec> frozen;

        // the bots
        MechanicHandle bounds;
        BoundsKey boundsKey;
        uint32 boundsAt = 0;
        MechanicHandle breathSpot;

        uint32 enrageAt = Tune::kEnrageMs;
        bool enraged = false;

        // counts (the kill line, `.dbtest zg gahzranka state`)
        uint32 geyserCasts = 0;
        uint32 geyserHits = 0;
        uint32 breaths = 0;
        uint32 breathFrozen = 0;
        uint32 slams = 0;
        uint32 coldSnaps = 0;
        uint32 coldSnapFrozen = 0;
        uint32 coldSnapDry = 0;
        uint32 frozenTotal = 0;
        uint32 iceBroken = 0;
        uint32 iceFreed = 0;
        uint32 riptideHits = 0;
        uint32 undertows = 0;
        uint32 floesMade = 0;
        uint32 puddlesMade = 0;
    };
}

struct boss_gahzranka_rework : public DungeonKit::RaidBossAI
{
    explicit boss_gahzranka_rework(Creature* creature)
        : RaidBossAI(creature, kSlot, MakeSpec()), _queue(std::make_shared<HitQueue>())
    {
        _arena.Configure(BankArena(), GuardOptions());
    }

    static DungeonKit::RaidBossSpec MakeSpec()
    {
        DungeonKit::RaidBossSpec spec;
        spec.dungeon = kLogDungeon;
        spec.key = kKey;
        spec.healthPerPlayer = Tune::kHealthPerPlayer;
        spec.heroicHealthPerPlayer = Tune::kHeroicHealthPerPlayer;
        // The players' auras of the fight (stripped map-wide at its end by the frame).
        spec.fightAuras = { SPELL_DRENCHED, SPELL_FLOODED, SPELL_FROZEN, SPELL_FROZEN_HEROIC, SPELL_FROST_BREATH_SLOW,
            SPELL_FROSTBITE };
        return spec;
    }

    // The arena guard (section 7 #15 A, GZ9): the pull brings in whoever is still off the bank 5 s after it; a player
    // in the Deep 5 s is brought back to him (a near teleport toward the shore's middle); he never chases a victim out
    // of the rectangle (he turns to the top threat on it); 3 s off it himself, or 10 s with nobody on it: he evades.
    static DungeonKit::ArenaGuardOptions GuardOptions()
    {
        DungeonKit::ArenaGuardOptions o;
        o.gripOnPull = true;
        o.pullGraceMs = Tune::kPullGraceMs;
        o.teleport = true;
        o.gripBack = true;
        o.graceMs = Tune::kDeepSummonMs;
        o.holdWhileVictimOff = true;
        o.switchWhenVictimOff = true;
        o.evadeWhenBossOff = true;
        o.bossGraceMs = Tune::kLeashMs;
        o.evadeNoTargetInsideMs = Tune::kNoTargetInsideMs;
        o.landing = [](Creature const* boss, Unit const* /*unit*/)
        {
            Vec const v = SummonLanding(PlaneOf(boss));
            return Position(v.x, v.y, kFloorZ);
        };
        o.logPrefix = "zg gahzranka arena";
        o.offArenaReason = "deep";
        return o;
    }

    static boss_gahzranka_rework* Of(Unit* unit)
    {
        Creature* c = unit ? unit->ToCreature() : nullptr;
        if (!c || c->GetEntry() != kEntry || !c->IsAIEnabled)
            return nullptr;
        return dynamic_cast<boss_gahzranka_rework*>(c->AI());
    }

    // ---- `.dbtest zg gahzranka <mechanic>` -------------------------------------------------------------------------

    bool TestGeyser() { return InFight() && (Geyser(), true); }
    bool TestBreath() { return InFight() && StartBreath(); }
    bool TestColdSnap() { return InFight() && StartColdSnap(); }
    bool TestSlam() { return InFight() && (Slam(), true); }
    bool TestFlood()
    {
        if (!InFight() || _f.flooded >= kBandCount)
            return false;
        Flood(_f.flooded + 1, "test");
        return true;
    }
    bool TestEbb() { return InFight() && (Ebb("test"), true); }
    bool TestEnrage() { return InFight() && !_f.enraged && (HardEnrage(), true); }
    bool TestSurface()
    {
        if (InFight())
            return false;
        Surface("test");
        return true;
    }

    // `freeze`: freezes the player (a test: Drenched or not).
    bool TestFreeze(Player* p)
    {
        if (!InFight() || !p || !p->IsAlive())
            return false;
        return Freeze(p, "test");
    }

    void PrintState(ChatHandler* handler)
    {
        uint32 const now = FightMs();
        bool const heroic = RaidBossAI::Heroic();
        handler->PSendSysMessage("gahzranka: {} fight {}s held {} heroic {} hp {:.1f}% cycle {} at {}s; surfacing {}",
            InFight() ? "in" : "out of", now / 1000, Held(), heroic ? 1 : 0, me->GetHealthPct(), _f.cycles,
            InFight() ? (now - _f.cycleStart) / 1000 : 0, _surfacing ? 1 : 0);
        handler->PSendSysMessage("gahzranka: tide {} bands (water to {:.1f} yd), kept {:.1f} yd after {} ebbs; "
            "puddles {} floes {} frozen {}; breath bar {} cold snap bar {} enrage {}", _f.flooded, WaterDepth(),
            _f.keptYd, _f.ebbs,
            _f.puddles.size(), _f.floes.size(), _f.frozen.size(), Until(_f.breathEndsAt, now),
            Until(_f.coldSnapEndsAt, now), _f.enraged ? std::string("on") : Until(_f.enrageAt, now));
        handler->PSendSysMessage("gahzranka: geysers {} (hits {}) breaths {} (frozen {}) slams {} cold snaps {} "
            "(frozen {}, dry {}) frozen {} (ice broken {}, freed {}) riptide {} undertow {} floes {} puddles {}",
            _f.geyserCasts,
            _f.geyserHits, _f.breaths, _f.breathFrozen, _f.slams, _f.coldSnaps, _f.coldSnapFrozen, _f.coldSnapDry,
            _f.frozenTotal, _f.iceBroken, _f.iceFreed, _f.riptideHits, _f.undertows, _f.floesMade, _f.puddlesMade);
        if (InFight() && _f.beatIndex < _beats.size())
            handler->PSendSysMessage("gahzranka: next beat {} in {}", BeatName(_beats[_f.beatIndex].beat),
                Until(_f.cycleStart + _beats[_f.beatIndex].atMs, now));
        if (Player* gm = handler->GetPlayer())
            handler->PSendSysMessage("gahzranka: you stand {} (band {})", WetName(WetOf(gm)),
                BandAt(gm->GetPositionX()));
        handler->PSendSysMessage("gahzranka: {}", StateLine());
    }

protected:
    // ---- the surfacing (section 7 #15 A, Df-16) --------------------------------------------------------------------

    void OnReset() override
    {
        me->SetHomePosition(kBankHome.x, kBankHome.y, kBankHome.z, kBankHome.o);
        // A body that appears in the lake takes no aggro until it has surfaced (UpdateIdle).
        if (!_surfacing && me->GetPositionX() > kInLakeAboveX)
            me->SetReactState(REACT_PASSIVE);
    }

    void UpdateIdle(uint32 diff) override
    {
        if (!me->IsAlive() || me->IsInEvadeMode())
            return;
        if (_surfacing)
        {
            _surfaceMs += diff;
            if (_surfaceMs >= kSurfaceTimeoutMs)
            {
                me->NearTeleportTo(kBankHome.x, kBankHome.y, kBankHome.z, kBankHome.o);
                FinishSurface("timeout");
            }
            return;
        }
        // A body in the lake (the instance's summon spot, a restore after a reload) comes up at the bank's edge.
        if (me->GetPositionX() > kInLakeAboveX)
            Surface("arrival");
    }

    void MovementInform(uint32 type, uint32 id) override
    {
        if (type == EFFECT_MOTION_TYPE && id == kSurfacePointId && _surfacing)
            FinishSurface("landed");
    }

    void OnPull(Unit* /*who*/) override
    {
        // Pulled before he came up (or mid-leap): he is put on the bank first.
        if (_surfacing || me->GetPositionX() > kInLakeAboveX)
        {
            me->NearTeleportTo(kBankHome.x, kBankHome.y, kBankHome.z, kBankHome.o);
            FinishSurface("pull");
        }
        _f = FightState{};
        ++_serial;
        _queue->fight = _serial;
        _queue->geyserHits.clear();
        _queue->breathHits.clear();
        bool const heroic = RaidBossAI::Heroic();
        _arena.Engage(me);
        _beats = CycleBeats(heroic);
        _f.cycleStart = FightMs();

        Talk(TEXT_PULL);
        me->AddAura(kStockThrash, me);

        // GZ5: one ZoneSet holds every puddle (a bot hazard; the beat Drenches).
        {
            MechanicRef ref = Mechanic::ZoneSet(me, BossMechanics::ZoneSets::Spec().Tick(Ms(Tune::kBeatMs)));
            ref.Color(BossMechanics::Color::Blue).Tag(TAG_PUDDLE);
            _f.puddleSet = ref.Handle();
        }
        DrawDeep();
        RefreshDescriptor();
        Log("plan", Acore::StringFormat("geysers={} cycle={}s beats={} enrage={}s "
            "arena=({:.0f},{:.0f})-({:.0f},{:.0f})",
            GeyserCount(Clamped(), heroic), Tune::kCycleMs / 1000, _beats.size(), _f.enrageAt / 1000, kBackX, kEastY,
            kWaterLineX, kWestY));
    }

    void OnFightEnd(DungeonKit::Raid::FightEnd why) override
    {
        bool const died = why == DungeonKit::Raid::FightEnd::Kill;
        for (MechanicHandle h : _f.bands)
            Cancel(h);
        for (MechanicHandle h : _f.deepLooks)
            Cancel(h);
        for (MechanicHandle h : { _f.keptLook, _f.breathCone, _f.puddleSet, _f.bounds, _f.breathSpot })
            Cancel(h);
        for (Floe const& floe : _f.floes)
        {
            Cancel(floe.look);
            for (ObjectGuid const& g : floe.discs)
                Despawn(g);
        }
        for (PuddleRec const& p : _f.puddles)
            Despawn(p.disc);
        for (FrozenRec const& f : _f.frozen)
            Despawn(f.block);
        if (!died)
            for (uint32 spell : { uint32(SPELL_HARD_ENRAGE), kStockThrash })
                me->RemoveAurasDueToSpell(spell);
        if (me->HasUnitState(UNIT_STATE_CASTING))
            me->InterruptNonMeleeSpells(false);
        _arena.Reset();
        Log("end", Acore::StringFormat("why={} cycles={} geysers={} breaths={} slams={} cold_snaps={} frozen={} "
            "broken={} freed={} riptide={} undertow={} floes={} puddles={}", DungeonKit::Raid::FightEndName(why),
            _f.cycles, _f.geyserCasts, _f.breaths, _f.slams, _f.coldSnaps, _f.frozenTotal, _f.iceBroken, _f.iceFreed,
            _f.riptideHits, _f.undertows, _f.floesMade, _f.puddlesMade));
        _f = FightState{};
        ++_serial;
        _queue->fight = _serial;
        _queue->geyserHits.clear();
        _queue->breathHits.clear();
    }

    void OnKill(Unit* /*killer*/) override
    {
        AddLoot(RaidBossAI::Heroic() ? kLootListHeroic : kLootListNormal);  // rule 1: the one allowed loot add
    }

    std::string KillDetail() const override
    {
        return Acore::StringFormat("cycles={} frozen={} broken={} ebbs={} kept={:.0f}", _f.cycles, _f.frozenTotal,
            _f.iceBroken, _f.ebbs, _f.keptYd);
    }

    std::string PullDetail() const override
    {
        return Acore::StringFormat("geysers={}", GeyserCount(Clamped(), RaidBossAI::Heroic()));
    }

    // The ice blocks join the fight (the raid breaks them); the look stalkers never do.
    bool ZoneSummon(Creature* summon) const override
    {
        return summon && summon->GetEntry() == NPC_ICE_BLOCK;
    }

    void OnSummoned(Creature* summon) override
    {
        if (!summon || summon->GetEntry() != NPC_ICE_BLOCK)
            return;
        ApplyAddHealth(summon, IceBlockHealth(RaidBossAI::Heroic()));
        summon->SetReactState(REACT_PASSIVE);
        summon->SetControlled(true, UNIT_STATE_ROOT);
    }

    void OnBeat() override
    {
        uint32 const now = FightMs();
        WaterBeat();
        if (!_f.enraged && now >= _f.enrageAt)
            HardEnrage();
        UpdateBounds(now);
    }

    void UpdateFight(uint32 diff) override
    {
        if (!_arena.Update(me, diff))
            return;
        uint32 const now = FightMs();
        DrainQueue();
        UpdateFrozen(now);
        UpdateGeysers(now);
        UpdateFloes(now);

        if (_f.breathEndsAt != kNever && now >= _f.breathEndsAt)
            ResolveBreath();
        if (_f.coldSnapEndsAt != kNever && now >= _f.coldSnapEndsAt)
            ResolveColdSnap();

        RunCycle(now);

        if (!me->HasUnitState(UNIT_STATE_CASTING))
            DoMeleeAttackIfReady();
    }

private:
    // ---- the surfacing ----------------------------------------------------------------------------------------------

    void Surface(char const* why)
    {
        _surfacing = true;
        _surfaceMs = 0;
        me->SetHomePosition(kBankHome.x, kBankHome.y, kBankHome.z, kBankHome.o);
        me->SetReactState(REACT_PASSIVE);
        me->SetUnitFlag(UNIT_FLAG_NON_ATTACKABLE);
        if (me->GetExactDist2d(kSurfaceSpot.x, kSurfaceSpot.y) > 3.f || me->GetPositionZ() < kWaterSurfaceZ - 3.f)
            me->NearTeleportTo(kSurfaceSpot.x, kSurfaceSpot.y, kSurfaceSpot.z, kSurfaceSpot.o);
        me->CastSpell(me, SPELL_SPLASH, true);
        me->GetMotionMaster()->MoveJump(kBankHome.x, kBankHome.y, kBankHome.z, kSurfaceJumpSpeedXY,
            kSurfaceJumpSpeedZ, kSurfacePointId);
        Log("surface", Acore::StringFormat("why={} from=({:.1f},{:.1f},{:.1f}) home=({:.1f},{:.1f},{:.1f})", why,
            me->GetPositionX(), me->GetPositionY(), me->GetPositionZ(), kBankHome.x, kBankHome.y, kBankHome.z));
    }

    void FinishSurface(char const* why)
    {
        _surfacing = false;
        me->RemoveUnitFlag(UNIT_FLAG_NON_ATTACKABLE);
        me->SetReactState(REACT_AGGRESSIVE);
        me->SetFacingTo(kBankHome.o);
        Log("surface", Acore::StringFormat("done why={} at=({:.1f},{:.1f},{:.1f})", why, me->GetPositionX(),
            me->GetPositionY(), me->GetPositionZ()));
    }

    // ---- the cycle --------------------------------------------------------------------------------------------------

    void RunCycle(uint32 now)
    {
        while (true)
        {
            if (_f.beatIndex >= _beats.size())
            {
                if (now < _f.cycleStart + Tune::kCycleMs)
                    return;
                _f.cycleStart += Tune::kCycleMs;
                _f.beatIndex = 0;
                ++_f.cycles;
                continue;
            }
            CycleBeat const& beat = _beats[_f.beatIndex];
            if (now < _f.cycleStart + beat.atMs)
                return;
            ++_f.beatIndex;
            Fire(beat.beat);
        }
    }

    void Fire(Beat beat)
    {
        switch (beat)
        {
            case Beat::Geyser: Geyser(); break;
            case Beat::Slam: Slam(); break;
            case Beat::Breath:
                if (!StartBreath())
                    Log("breath", "skipped reason=no-tank-or-casting");
                break;
            case Beat::Flood1: Flood(1, "cycle"); break;
            case Beat::Flood2: Flood(2, "cycle"); break;
            case Beat::Flood3: Flood(3, "cycle"); break;
            case Beat::BreathSpot: BreathSpotPark(); break;
            case Beat::ColdSnap:
                if (!StartColdSnap())
                    Log("cold-snap", "skipped reason=casting");
                break;
            case Beat::Ebb: Ebb("cycle"); break;
        }
    }

    uint32 CycleTime(uint32 now) const
    {
        return now >= _f.cycleStart ? now - _f.cycleStart : 0;
    }

    // ---- the tide (GZ1, GZ11) ---------------------------------------------------------------------------------------

    float WaterDepth() const
    {
        return FloodDepth(_f.flooded, _f.keptYd);
    }

    void Flood(uint32 bands, char const* why)
    {
        uint32 const now = FightMs();
        uint32 const from = _f.flooded;
        _f.flooded = std::min<uint32>(bands, kBandCount);
        // The drawn bands: one line per newly flooded band, from its water side 27.3 yd toward the back, the whole
        // width, lasting until the ebb (cancelled there).
        uint32 const ebbAt = _f.cycleStart + Tune::kEbbMs;
        uint32 const lasts = (ebbAt > now ? ebbAt - now : 0) + Tune::kCycleMs;
        for (uint32 band = from; band < _f.flooded; ++band)
        {
            Position const start = At({ XAtDepth(float(band) * kBandYd), kArenaCenter.y }, kFloorZ, kPi);
            MechanicRef ref = Mechanic::Line(me, BossMechanics::Anchor(start), kPi, kBandYd, kWestY - kEastY,
                Ms(Tune::kFloodWarnMs));
            if (ref.IsValid())
            {
                ref.Persistent(Ms(lasts), Ms(0)).Decoy().Color(BossMechanics::Color::Blue).Tag(TAG_TIDE);
                _f.bands.push_back(ref.Handle());
            }
        }
        if (from == 0 && _f.flooded >= 1)
            Talk(TEXT_TIDE_RISES);
        if (_f.flooded >= kBandCount && from < kBandCount)
            Talk(TEXT_WHOLE_SHORE);
        LogCycle("tide", Acore::StringFormat("flood bands={} water={:.1f}yd why={}", _f.flooded, WaterDepth(), why));
        _f.boundsAt = 0;        // the bots' dry ground now
    }

    void Ebb(char const* why)
    {
        bool const heroic = RaidBossAI::Heroic();
        // GZ12 (H): everyone standing in water now is dragged 15 yd toward the lake; the Frozen stay in their ice.
        if (heroic)
            for (Player* p : FightPlayers())
            {
                Wet const wet = WetOf(p);
                if (!UndertowTakes(wet, IsFrozen(p)))
                    continue;
                Vec const to = UndertowTo(PlaneOf(p));
                float const z = me->GetMapWaterOrGroundLevel(to.x, to.y, p->GetPositionZ() + 5.f);
                DungeonKit::JumpTo(p, Position(to.x, to.y, std::max(z, kWaterSurfaceZ)), Tune::kUndertowSpeedXY,
                    Tune::kUndertowMinSpeedZ, SPELL_UNDERTOW, me);
                ++_f.undertows;
                Log("undertow", Acore::StringFormat("player={} from=({:.1f},{:.1f}) to=({:.1f},{:.1f}) wet={}",
                    p->GetName(), p->GetPositionX(), p->GetPositionY(), to.x, to.y, WetName(wet)));
            }
        _f.flooded = 0;
        for (MechanicHandle h : _f.bands)
            Cancel(h);
        _f.bands.clear();
        // GZ5: the ebb takes the lower bands' puddles (H every one).
        uint32 taken = 0;
        for (auto it = _f.puddles.begin(); it != _f.puddles.end();)
        {
            if (PuddleStaysAtEbb(it->puddle.at, heroic))
            {
                ++it;
                continue;
            }
            DropPuddle(*it);
            it = _f.puddles.erase(it);
            ++taken;
        }
        Talk(TEXT_EBB);
        // GZ11 (H): the low-water line stands 9 yd higher after every ebb.
        if (heroic)
        {
            ++_f.ebbs;
            _f.keptYd = KeptYd(_f.ebbs);
            Cancel(_f.keptLook);
            Position const start = At({ kWaterLineX, kArenaCenter.y }, kFloorZ, kPi);
            MechanicRef ref = Mechanic::Line(me, BossMechanics::Anchor(start), kPi, _f.keptYd, kWestY - kEastY,
                Ms(Tune::kFloodWarnMs));
            if (ref.IsValid())
            {
                ref.Persistent(kWholeFight, Ms(0)).Decoy().Color(BossMechanics::Color::Blue).Tag(TAG_TIDE_KEPT);
                _f.keptLook = ref.Handle();
            }
            Talk(TEXT_TIDE_KEEPS);
        }
        LogCycle("tide", Acore::StringFormat("ebb puddles_taken={} puddles_left={} kept={:.1f}yd ebbs={} why={}", taken,
            _f.puddles.size(), _f.keptYd, _f.ebbs, why));
        _f.boundsAt = 0;
    }

    // GZ9: the Deep's land sides as three drawn 20 yd strips (the lake side is real water).
    void DrawDeep()
    {
        float constexpr kStripYd = 20.f;
        float const width = kWestY - kEastY;
        struct Strip
        {
            Vec from;
            float length;
            float width;
        };
        Strip const strips[] = {
            { { kBackX, kArenaCenter.y }, kStripYd, width },                                         // south
            { { kWaterLineX, kEastY - kStripYd / 2.f }, kShoreDepthYd + kStripYd, kStripYd },        // east
            { { kWaterLineX, kWestY + kStripYd / 2.f }, kShoreDepthYd + kStripYd, kStripYd },        // west
        };
        for (Strip const& s : strips)
        {
            MechanicRef ref = Mechanic::Line(me, BossMechanics::Anchor(At(s.from, kFloorZ, kPi)), kPi, s.length,
                s.width, Ms(Tune::kFloodWarnMs));
            if (ref.IsValid())
            {
                ref.Persistent(kWholeFight, Ms(0)).Decoy().Color(BossMechanics::Color::Blue).Tag(TAG_DEEP);
                _f.deepLooks.push_back(ref.Handle());
            }
        }
    }

    // ---- the water's beat (GZ2, GZ9) --------------------------------------------------------------------------------

    Wet WetOf(WorldObject const* o) const
    {
        std::vector<Puddle> puddles;
        puddles.reserve(_f.puddles.size());
        for (PuddleRec const& p : _f.puddles)
            puddles.push_back(p.puddle);
        std::vector<Cone> floes;
        floes.reserve(_f.floes.size());
        for (Floe const& f : _f.floes)
            floes.push_back(f.cone);
        if (o->GetPositionZ() < kArenaZMin)
            return Wet::Deep;
        return WetAt(o->GetPositionX(), o->GetPositionY(), WaterDepth(), puddles, floes);
    }

    // Each second: everyone in water (a flooded band, a puddle, the Deep) is Drenched for 8 s more and slowed;
    // the Deep's Riptide on top.
    void WaterBeat()
    {
        for (Player* p : FightPlayers())
        {
            Wet const wet = WetOf(p);
            if (wet == Wet::Dry)
                continue;
            Refresh(p, SPELL_DRENCHED);
            Refresh(p, SPELL_FLOODED);
            if (wet == Wet::Deep)
            {
                me->CastSpell(p, SPELL_RIPTIDE, true);
                ++_f.riptideHits;
            }
        }
    }

    void Refresh(Unit* target, uint32 spell)
    {
        if (Aura* aura = target->GetAura(spell, me->GetGUID()))
            aura->RefreshDuration();
        else
            me->AddAura(spell, target);
    }

    // ---- cold, Frozen and the ice (GZ3) -----------------------------------------------------------------------------

    bool IsFrozen(Unit const* p) const
    {
        return p->HasAura(SPELL_FROZEN) || p->HasAura(SPELL_FROZEN_HEROIC);
    }

    // Any of his cold on a Drenched player freezes them.
    bool Chill(Player* p, char const* why)
    {
        if (!p || !p->IsAlive() || !p->HasAura(SPELL_DRENCHED) || IsFrozen(p))
            return false;
        return Freeze(p, why);
    }

    bool Freeze(Player* p, char const* why)
    {
        if (IsFrozen(p))
            return false;
        bool const heroic = RaidBossAI::Heroic();
        uint32 const spell = heroic ? SPELL_FROZEN_HEROIC : SPELL_FROZEN;
        me->CastSpell(p, spell, true);
        if (!p->HasAura(spell))
        {
            Log("frozen", Acore::StringFormat("refused player={} why={} (immune)", p->GetName(), why));
            return false;
        }
        FrozenRec rec;
        rec.player = p->GetGUID();
        rec.atMs = FightMs();
        rec.why = why;
        if (Creature* block = me->SummonCreature(NPC_ICE_BLOCK, p->GetPosition(), TEMPSUMMON_MANUAL_DESPAWN))
            rec.block = block->GetGUID();
        _f.frozen.push_back(rec);
        ++_f.frozenTotal;
        LogCycle("frozen", Acore::StringFormat("player={} why={} block={} live={}", p->GetName(), why,
            rec.block.IsEmpty() ? 0 : 1, _f.frozen.size()));
        return true;
    }

    // The ice and the player go together: the block dies (broken) or the aura goes (dispelled, run out, dead).
    void UpdateFrozen(uint32 now)
    {
        for (auto it = _f.frozen.begin(); it != _f.frozen.end();)
        {
            Player* p = ObjectAccessor::GetPlayer(*me, it->player);
            Creature* block = me->GetMap()->GetCreature(it->block);
            bool const held = p && p->IsInWorld() && p->IsAlive() && IsFrozen(p);
            bool const iceUp = block && block->IsAlive();
            if (held && iceUp)
            {
                ++it;
                continue;
            }
            if (held)
            {
                p->RemoveAurasDueToSpell(SPELL_FROZEN);
                p->RemoveAurasDueToSpell(SPELL_FROZEN_HEROIC);
                ++_f.iceBroken;
                LogCycle("frozen", Acore::StringFormat("broken player={} after={}s", p->GetName(),
                    (now - it->atMs) / 1000));
            }
            else
            {
                ++_f.iceFreed;
                Log("frozen", Acore::StringFormat("freed player={} after={}s ({})", p ? p->GetName() : std::string("-"),
                    (now - it->atMs) / 1000, !p || !p->IsAlive() ? "dead or gone" : "dispelled or run out"));
            }
            if (block)
                block->DespawnOrUnsummon();
            it = _f.frozen.erase(it);
        }
    }

    // ---- GZ4 Massive Geyser and GZ5 puddles -------------------------------------------------------------------------

    void Geyser()
    {
        bool const heroic = RaidBossAI::Heroic();
        DungeonKit::PickRule rule;
        rule.nonTank = false;
        rule.maxRange = kFightRangeYd + kShoreDepthYd / 2.f;
        // Rule 14: only players on the shore (never one in the Deep).
        for (Player* p : FightPlayers())
            if (!_arena.Contains(p))
                rule.exclude.push_back(p->GetGUID().GetRawValue());
        std::vector<Player*> const picks = DungeonKit::PickPlayers(me, rule, GeyserCount(Clamped(), heroic));
        uint32 const now = FightMs();
        std::weak_ptr<HitQueue> queue = _queue;
        uint32 const serial = _serial;
        for (Player* p : picks)
        {
            Vec const c = ClampIntoArena(PlaneOf(p), Tune::kGeyserRadiusYd);
            Position const at = OnFloor(c, p->GetPositionZ());
            MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(at), Tune::kGeyserRadiusYd,
                Ms(Tune::kGeyserWarnMs));
            if (!ref.IsValid())
                continue;
            ref.Damage(GeyserPct(heroic)).TankDamage(GeyserPct(heroic)).School(kSchoolFrost).Spell(SPELL_GEYSER_HIT)
                .Within(ArenaBounds()).Tag(TAG_GEYSER).OnHit([queue, serial](Unit* hit)
                {
                    if (std::shared_ptr<HitQueue> q = queue.lock())
                        if (q->fight == serial && hit && hit->IsPlayer())
                            q->geyserHits.push_back(hit->GetGUID());
                });
            _f.geysers.push_back({ at, now + Tune::kGeyserWarnMs });
        }
        ++_f.geyserCasts;
        LogCycle("geyser", Acore::StringFormat("n={} spots={} per={}", _f.geyserCasts, picks.size(),
            heroic ? Tune::kHeroicGeyserPerK : Tune::kGeyserPerK));
    }

    // The geysers land: the column's look and the puddle (the hits come through the queue).
    void UpdateGeysers(uint32 now)
    {
        for (auto it = _f.geysers.begin(); it != _f.geysers.end();)
        {
            if (now < it->landsAt)
            {
                ++it;
                continue;
            }
            if (Creature* look = me->SummonCreature(NPC_WATER, it->at, TEMPSUMMON_TIMED_DESPAWN, 3000))
                look->CastSpell(look, SPELL_GEYSER_LOOK, true);
            AddPuddle(it->at);
            it = _f.geysers.erase(it);
        }
    }

    void AddPuddle(Position const& at)
    {
        PuddleRec rec;
        rec.puddle.at = { at.GetPositionX(), at.GetPositionY() };
        rec.puddle.radius = Tune::kPuddleRadiusYd;
        rec.z = at.GetPositionZ();
        if (_f.puddleSet)
            rec.circle = Mechanic::ZoneSetAdd(me, _f.puddleSet, at, Tune::kPuddleRadiusYd, Ms(0));
        if (Creature* disc = me->SummonCreature(NPC_WATER, at, TEMPSUMMON_MANUAL_DESPAWN))
        {
            disc->SetDisplayId(kDisplayPuddleDisc, DiscScale(Tune::kPuddleRadiusYd));
            rec.disc = disc->GetGUID();
        }
        _f.puddles.push_back(rec);
        ++_f.puddlesMade;
        _f.boundsAt = 0;
    }

    void DropPuddle(PuddleRec const& p)
    {
        if (_f.puddleSet && p.circle)
            Mechanic::ZoneSetRemove(me, _f.puddleSet, p.circle);
        Despawn(p.disc);
    }

    // ---- GZ7 Frost Breath and GZ10 floes ----------------------------------------------------------------------------

    bool StartBreath()
    {
        Unit* tank = me->GetVictim();
        if (!tank || me->HasUnitState(UNIT_STATE_CASTING) || _f.breathEndsAt != kNever)
            return false;
        bool const heroic = RaidBossAI::Heroic();
        me->SetFacingToObject(tank);
        SpellCastResult const result = me->CastSpell(me, SPELL_FROST_BREATH_BAR, kBarCastFlags);
        if (result != SPELL_CAST_OK)
        {
            Log("breath", Acore::StringFormat("refused result={}", uint32(result)));
            return false;
        }
        _f.breathEndsAt = FightMs() + Tune::kBreathCastMs;
        _f.breathTank = tank->GetGUID();
        std::weak_ptr<HitQueue> queue = _queue;
        uint32 const serial = _serial;
        MechanicRef ref = Mechanic::Cone(me, me, Tune::kBreathAngleDeg, Tune::kBreathLengthYd,
            Ms(Tune::kBreathCastMs), BossMechanics::TankExempt::Yes);
        if (ref.IsValid())
        {
            ref.Damage(BreathPct(heroic)).School(kSchoolFrost).Spell(SPELL_FROST_BREATH_HIT)
                .Rider(SPELL_FROST_BREATH_SLOW).Within(ArenaBounds()).Color(BossMechanics::Color::White)
                .Tag(TAG_FROST_BREATH).OnHit([queue, serial](Unit* hit)
                {
                    if (std::shared_ptr<HitQueue> q = queue.lock())
                        if (q->fight == serial && hit && hit->IsPlayer())
                            q->breathHits.push_back(hit->GetGUID());
                });
            _f.breathCone = ref.Handle();
        }
        Log("breath", Acore::StringFormat("bar n={} tank={}", _f.breaths + 1, tank->GetName()));
        return true;
    }

    void ResolveBreath()
    {
        _f.breathEndsAt = kNever;
        _f.breathCone = MechanicHandle{};       // it resolves on this tick
        Cancel(_f.breathSpot);
        _f.breathSpot = MechanicHandle{};
        ++_f.breaths;
        bool const heroic = RaidBossAI::Heroic();
        // The tank: the hit on the tank row, the slow, Frostbite, and the ice when Drenched.
        Unit* tank = ObjectAccessor::GetUnit(*me, _f.breathTank);
        bool tankHit = false;
        if (tank && tank->IsAlive() && tank->GetMap() == me->GetMap()
            && me->GetExactDist2d(tank) <= Tune::kBreathTankReachYd)
        {
            me->CastSpell(tank, SPELL_FROST_BREATH_TANK, true);
            me->CastSpell(tank, SPELL_FROST_BREATH_SLOW, true);
            me->CastSpell(tank, SPELL_FROSTBITE, true);
            if (Player* p = tank->ToPlayer())
                if (Chill(p, "breath"))
                    ++_f.breathFrozen;
            tankHit = true;
        }
        // GZ10 (H): the cone freezes for 20 s.
        if (heroic)
            AddFloe(Cone{ PlaneOf(me), me->GetOrientation() });
        LogCycle("breath", Acore::StringFormat("resolve n={} tank={} tank_hit={} floe={}", _f.breaths,
            tank ? tank->GetName() : std::string("-"), tankHit ? 1 : 0, heroic ? 1 : 0));
        _f.breathTank = ObjectGuid::Empty;
    }

    void AddFloe(Cone const& cone)
    {
        uint32 const now = FightMs();
        Floe floe;
        floe.id = _f.nextFloeId++;
        floe.cone = cone;
        floe.z = me->GetPositionZ();
        floe.endsMs = now + Tune::kFloeMs;
        // The look: a white cone (a decoy: the bots read the floe in the dry ground's bounds) and frost discs along
        // its axis where they lie on the shore (VR GZ10).
        Position const apex = At(cone.apex, floe.z, cone.facing);
        MechanicRef ref = Mechanic::Zone(me, BossMechanics::Shapes::Cone(BossMechanics::Anchor(apex),
            Tune::kBreathAngleDeg, Tune::kBreathLengthYd), Ms(Tune::kBeatMs / 4));
        if (ref.IsValid())
        {
            ref.Persistent(Ms(Tune::kFloeMs), Ms(0)).Decoy().Color(BossMechanics::Color::White).Tag(TAG_FLOE);
            floe.look = ref.Handle();
        }
        for (uint32 i = 1; i <= Tune::kFloeDiscs; ++i)
        {
            float const d = Tune::kBreathLengthYd * float(i) / float(Tune::kFloeDiscs + 1);
            Vec const at{ cone.apex.x + d * std::cos(cone.facing), cone.apex.y + d * std::sin(cone.facing) };
            if (!InArena(at.x, at.y))
                continue;
            if (Creature* disc = me->SummonCreature(NPC_WATER, OnFloor(at, floe.z), TEMPSUMMON_MANUAL_DESPAWN))
            {
                disc->SetDisplayId(kDisplayIceDisc, DiscScale(Tune::kFloeDiscRadiusYd));
                floe.discs.push_back(disc->GetGUID());
            }
        }
        _f.floes.push_back(floe);
        ++_f.floesMade;
        _f.boundsAt = 0;
        // The Drenched standing in the cone are Frozen by the cone's hit list (the queue); none here twice.
        LogCycle("floe", Acore::StringFormat("add id={} apex=({:.1f},{:.1f}) facing={:.2f} live={}", floe.id,
            cone.apex.x, cone.apex.y, cone.facing, _f.floes.size()));
    }

    void UpdateFloes(uint32 now)
    {
        for (auto it = _f.floes.begin(); it != _f.floes.end();)
        {
            if (now < it->endsMs)
            {
                ++it;
                continue;
            }
            Cancel(it->look);
            for (ObjectGuid const& g : it->discs)
                Despawn(g);
            Log("floe", Acore::StringFormat("thaw id={}", it->id));
            it = _f.floes.erase(it);
            _f.boundsAt = 0;
        }
    }

    // (H) from the second band's flood to the 30 s Breath: the bot tank leads him 6 yd into the back band, so with the
    // raid behind him on the back band the Breath (a Frontal) points down the shore over the flood.
    void BreathSpotPark()
    {
        Cancel(_f.breathSpot);
        BossMechanics::Eligibility tankOnly;
        tankOnly.roles = BossMechanics::Role::Tank;
        Vec const spot = BreathSpot(me->GetPositionY());
        uint32 const now = FightMs();
        uint32 const breathAt = _f.cycleStart + 30000 + Tune::kBreathCastMs;
        MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(OnFloor(spot, kFloorZ)),
            Tune::kBreathSpotRadiusYd, Ms(breathAt > now ? breathAt - now : Tune::kBreathCastMs));
        if (ref.IsValid())
        {
            ref.ParkTogether(me).NoTelegraph().Eligible(tankOnly).Within(ArenaBounds()).Tag(TAG_BREATH_SPOT);
            _f.breathSpot = ref.Handle();
        }
        Log("breath-spot", Acore::StringFormat("at=({:.1f},{:.1f})", spot.x, spot.y));
    }

    // ---- GZ6 Cold Snap ----------------------------------------------------------------------------------------------

    bool StartColdSnap()
    {
        if (me->HasUnitState(UNIT_STATE_CASTING) || _f.coldSnapEndsAt != kNever)
            return false;
        SpellCastResult const result = me->CastSpell(me, SPELL_COLD_SNAP_BAR, kBarCastFlags);
        if (result != SPELL_CAST_OK)
        {
            Log("cold-snap", Acore::StringFormat("refused result={}", uint32(result)));
            return false;
        }
        Talk(TEXT_COLD_SNAP);
        _f.coldSnapEndsAt = FightMs() + Tune::kColdSnapCastMs;
        Log("cold-snap", Acore::StringFormat("bar n={}", _f.coldSnaps + 1));
        return true;
    }

    void ResolveColdSnap()
    {
        _f.coldSnapEndsAt = kNever;
        ++_f.coldSnaps;
        uint32 frozen = 0;
        uint32 dry = 0;
        for (Player* p : FightPlayers())
        {
            if (IsFrozen(p))
                continue;
            if (p->HasAura(SPELL_DRENCHED))
            {
                if (Freeze(p, "cold-snap"))
                    ++frozen;
                continue;
            }
            me->CastSpell(p, SPELL_COLD_SNAP_HIT, true);
            ++dry;
        }
        _f.coldSnapFrozen += frozen;
        _f.coldSnapDry += dry;
        LogCycle("cold-snap", Acore::StringFormat("resolve n={} frozen={} dry={}", _f.coldSnaps, frozen, dry));
    }

    // ---- GZ8 Slam ---------------------------------------------------------------------------------------------------

    void Slam()
    {
        float const speedXY = SlamSpeedXY();
        uint32 hit = 0;
        for (Player* p : FightPlayers())
        {
            me->CastSpell(p, SPELL_SLAM, true);
            if (!IsFrozen(p))
                p->KnockbackFrom(me->GetPositionX(), me->GetPositionY(), speedXY, Tune::kSlamSpeedZ);
            ++hit;
        }
        ++_f.slams;
        LogCycle("slam", Acore::StringFormat("n={} hit={}", _f.slams, hit));
    }

    // ---- GZ13 -------------------------------------------------------------------------------------------------------

    void HardEnrage()
    {
        _f.enraged = true;
        me->CastSpell(me, SPELL_HARD_ENRAGE, true);
        Talk(TEXT_HARD_ENRAGE);
        LogCycle("enrage", Acore::StringFormat("at={}s", FightMs() / 1000));
    }

    // ---- the queue (registry hits, RB-19) ---------------------------------------------------------------------------

    void DrainQueue()
    {
        if (!_queue->geyserHits.empty())
        {
            std::vector<ObjectGuid> hits;
            hits.swap(_queue->geyserHits);
            for (ObjectGuid const& guid : hits)
                if (Player* p = ObjectAccessor::GetPlayer(*me, guid))
                    GeyserLanded(p);
        }
        if (!_queue->breathHits.empty())
        {
            std::vector<ObjectGuid> hits;
            hits.swap(_queue->breathHits);
            for (ObjectGuid const& guid : hits)
                if (Player* p = ObjectAccessor::GetPlayer(*me, guid))
                    if (Chill(p, "breath"))
                        ++_f.breathFrozen;
        }
    }

    // GZ4: a player hit is Drenched and thrown 20 yd toward the middle of the shore (the landing on the floor, rule
    // 19).
    void GeyserLanded(Player* p)
    {
        if (!p->IsAlive())
            return;
        ++_f.geyserHits;
        Refresh(p, SPELL_DRENCHED);
        if (IsFrozen(p))
            return;
        Throw const t = GeyserThrow(PlaneOf(p));
        if (t.distance > 0.5f)
            p->KnockbackFrom(t.from.x, t.from.y, t.speedXY, t.speedZ);
        Log("geyser", Acore::StringFormat("hit player={} throw={:.1f}yd to=({:.1f},{:.1f})", p->GetName(), t.distance,
            t.land.x, t.land.y));
    }

    // ---- the bots: the dry ground (Strict bounds) and the descriptor ------------------------------------------------

    void UpdateBounds(uint32 now)
    {
        bool const heroic = RaidBossAI::Heroic();
        uint32 const t = CycleTime(now);
        // The water as it will stand 3 s from now (never less than now): a band about to flood is left early.
        uint32 const ahead = (t + Tune::kDryLookaheadMs) % Tune::kCycleMs;
        uint32 const bands = std::max(_f.flooded, FloodedBandsAt(ahead, heroic));
        float const depth = FloodDepth(bands, _f.keptYd);
        // A Slam within 3 s: only the ground the push leaves dry behind (SlamSafe).
        bool slamSoon = false;
        for (CycleBeat const& b : _beats)
            if (b.beat == Beat::Slam && b.atMs >= t && b.atMs - t <= Tune::kSlamLookaheadMs)
                slamSoon = true;
        BoundsKey key;
        key.box = DryBox(depth);
        if (slamSoon)
            key.box = SlamSafe(key.box, PlaneOf(me), Tune::kSlamMarginYd);
        for (Floe const& f : _f.floes)
            key.floes.push_back(f.id);
        bool const changed = !(key == _f.boundsKey);
        if (!changed && _f.bounds && now < _f.boundsAt)
            return;
        Cancel(_f.bounds);
        _f.bounds = MechanicHandle{};
        _f.boundsKey = key;
        _f.boundsAt = now + Tune::kBoundsRefreshMs;

        BossMechanics::SpotBounds bounds;
        if (!key.box.Empty())
            bounds.Rect(key.box.minX, key.box.minY, key.box.maxX, key.box.maxY, kArenaZMin, kArenaZMax);
        uint32 floeAreas = 0;
        for (Floe const& f : _f.floes)
        {
            std::vector<Vec> const poly = FloeBoundsPolygon(f.cone);
            if (poly.empty())
                continue;
            std::vector<Position> points;
            for (Vec const& v : poly)
                points.push_back(At(v, f.z));
            bounds.Polygon(std::move(points), kArenaZMin, kArenaZMax);
            ++floeAreas;
        }
        if (bounds.areas.empty())
        {
            if (changed)
                Log("dry-ground", Acore::StringFormat("none water={:.1f}yd", depth));
            return;
        }
        bounds.Strict();
        MechanicRef ref = Mechanic::Spot(me, {}, Ms(Tune::kBoundsMs));
        if (ref.IsValid())
        {
            ref.NoTelegraph().Within(bounds).Tag(TAG_DRY_GROUND);
            _f.bounds = ref.Handle();
        }
        if (changed)
            Log("dry-ground", Acore::StringFormat("box=({:.1f},{:.1f})-({:.1f},{:.1f}) floes={} water={:.1f}yd slam={}",
                key.box.minX, key.box.minY, key.box.maxX, key.box.maxY, floeAreas, depth, slamSoon ? 1 : 0));
    }

    void RefreshDescriptor()
    {
        BossMechanics::Descriptor d;
        // GZ3: Frozen is loss of control: an urgent Magic dispel; the ice blocks die first.
        d.dispels.push_back(BossMechanics::DispelEntry(SPELL_FROZEN, 3, true));
        d.dispels.push_back(BossMechanics::DispelEntry(SPELL_FROZEN_HEROIC, 3, true));
        d.targets.emplace_back(uint32(NPC_ICE_BLOCK), int8(1), BossMechanics::Who::Dps);
        // GZ7: Frostbite on the tank: the other tank takes him.
        d.tauntSwaps.emplace_back(kEntry, uint32(SPELL_FROSTBITE), uint8(1));
        Mechanic::Describe(me, std::move(d));
    }

    // ---- units, the floor -------------------------------------------------------------------------------------------

    // The players of the fight (rule 14): alive, not GMs, on or round the bank (the Deep included), not on the ring
    // ledge or Hakkar's deck above.
    std::vector<Player*> FightPlayers()
    {
        std::vector<Player*> out;
        for (auto const& ref : me->GetMap()->GetPlayers())
        {
            Player* p = ref.GetSource();
            if (!p || !p->IsInWorld() || !p->IsAlive() || p->IsGameMaster())
                continue;
            if (std::hypot(p->GetPositionX() - kArenaCenter.x, p->GetPositionY() - kArenaCenter.y) > kFightRangeYd
                || p->GetPositionZ() < kFightZMin || p->GetPositionZ() > kFightZMax)
                continue;
            out.push_back(p);
        }
        return out;
    }

    // A spot on the bank's floor near `nearZ` (the map's height there; the floor's mean height when none is found).
    Position OnFloor(Vec v, float nearZ) const
    {
        float const z = me->GetMapHeight(v.x, v.y, std::max(nearZ, kFloorZ) + 5.f);
        bool const ok = z > INVALID_HEIGHT && z >= kArenaZMin && z <= kArenaZMax;
        return Position(v.x, v.y, ok ? z : kFloorZ);
    }

    void Cancel(MechanicHandle h)
    {
        if (h)
            Mechanic::Cancel(me, h);
    }

    void Despawn(ObjectGuid const& guid)
    {
        if (guid.IsEmpty())
            return;
        if (Creature* c = me->GetMap()->GetCreature(guid))
            c->DespawnOrUnsummon();
    }

    FightState _f;
    std::vector<CycleBeat> _beats;
    std::shared_ptr<HitQueue> _queue;
    uint32 _serial = 0;
    DungeonKit::ArenaGuard _arena;
    bool _surfacing = false;
    uint32 _surfaceMs = 0;
};

// ---- the lure (spell 24325, Pagle's Pointe) -------------------------------------------------------------------------

// The stock flow on the raid's one summon path: 2 s after the cast the Mudskunk Lure floats at the Pointe for 5 s, then
// the fisher splashes and the instance summons him (ZulGurubKit::SummonEncounter: refused when he stands, fights or is
// DONE). Wave 2 binds it in place of spell_pagles_point_cast (gahzranka.py).
class spell_zg_pagles_point_cast : public SpellScript
{
    PrepareSpellScript(spell_zg_pagles_point_cast);

    void OnEffect(SpellEffIndex /*effIndex*/)
    {
        Unit* caster = GetCaster();
        InstanceScript* instance = caster ? ZulGurubKit::ZgInstance(caster) : nullptr;
        if (!instance)
            return;
        // The stock check: he stands (a guid stored) or is DONE; the instance answers the same again at the summon.
        if (instance->GetData(DATA_GAHZRANKA) || instance->GetBossState(DATA_GAHZRANKA) == IN_PROGRESS)
        {
            LOG_INFO("module.dungeonbosses", "zg gahzranka lure refused caster={} (he stands, fights or is done)",
                caster->GetName());
            return;
        }
        caster->m_Events.AddEventAtOffset([caster]()
        {
            if (GameObject* lure = caster->SummonGameObject(GO_MUDSKUNK_LURE, kPaglesPointe.x, kPaglesPointe.y,
                kLureZ, 1.f, 0.f, 0.f, 0.f, 0.f, 30))
                lure->DespawnOrUnsummon(5s);
            caster->m_Events.AddEventAtOffset([caster]()
            {
                InstanceScript* inst = ZulGurubKit::ZgInstance(caster);
                if (!inst)
                    return;
                caster->CastSpell(caster, kStockSplash, true);
                SummonVerdict const v = ZulGurubKit::SummonEncounter(inst, kSummonGahzranka);
                LOG_INFO("module.dungeonbosses", "zg gahzranka lure caster={} summon verdict={}", caster->GetName(),
                    uint32(v));
            }, 5s);
        }, 2s);
    }

    void Register() override
    {
        OnEffectLaunch += SpellEffectFn(spell_zg_pagles_point_cast::OnEffect, EFFECT_1, SPELL_EFFECT_SEND_EVENT);
    }
};

// ---- `.dbtest zg gahzranka <subcommand>` ----------------------------------------------------------------------------

namespace
{
    boss_gahzranka_rework* FindAI(ChatHandler* handler)
    {
        Creature* boss = ZgTest::FindBoss(handler, kEntry);
        boss_gahzranka_rework* ai = boss_gahzranka_rework::Of(boss);
        if (boss && !ai)
            handler->SendErrorMessage("gahzranka: not on boss_gahzranka_rework (wave 2 unbound?)");
        return ai;
    }

    bool FireMech(ChatHandler* handler, bool (boss_gahzranka_rework::*fire)(), char const* what)
    {
        boss_gahzranka_rework* ai = FindAI(handler);
        if (!ai)
            return false;
        if (!(ai->*fire)())
        {
            handler->SendErrorMessage("gahzranka {}: refused (not fighting, casting, or nothing to do)", what);
            return false;
        }
        handler->PSendSysMessage("gahzranka {}: fired", what);
        return true;
    }

    bool HandleInfo(ChatHandler* handler)
    {
        return ZgTest::ShowBossInfo(handler, kEntry, kSlot);
    }

    bool HandleState(ChatHandler* handler)
    {
        boss_gahzranka_rework* ai = FindAI(handler);
        if (!ai)
            return false;
        ai->PrintState(handler);
        return true;
    }

    bool HandleGeyser(ChatHandler* handler) { return FireMech(handler, &boss_gahzranka_rework::TestGeyser, "geyser"); }
    bool HandleBreath(ChatHandler* handler) { return FireMech(handler, &boss_gahzranka_rework::TestBreath, "breath"); }
    bool HandleColdSnap(ChatHandler* handler)
    {
        return FireMech(handler, &boss_gahzranka_rework::TestColdSnap, "coldsnap");
    }
    bool HandleSlam(ChatHandler* handler) { return FireMech(handler, &boss_gahzranka_rework::TestSlam, "slam"); }
    bool HandleFlood(ChatHandler* handler) { return FireMech(handler, &boss_gahzranka_rework::TestFlood, "flood"); }
    bool HandleEbb(ChatHandler* handler) { return FireMech(handler, &boss_gahzranka_rework::TestEbb, "ebb"); }
    bool HandleEnrage(ChatHandler* handler) { return FireMech(handler, &boss_gahzranka_rework::TestEnrage, "enrage"); }
    bool HandleSurface(ChatHandler* handler)
    {
        return FireMech(handler, &boss_gahzranka_rework::TestSurface, "surface");
    }

    // `freeze`: the selected player, else the GM.
    bool HandleFreeze(ChatHandler* handler)
    {
        boss_gahzranka_rework* ai = FindAI(handler);
        if (!ai)
            return false;
        Player* target = handler->getSelectedPlayerOrSelf();
        if (!ai->TestFreeze(target))
        {
            handler->SendErrorMessage("gahzranka freeze: refused (not fighting, no living player, or already frozen)");
            return false;
        }
        handler->PSendSysMessage("gahzranka freeze: {} is Frozen", target->GetName());
        return true;
    }

    ChatCommandTable const& GahzrankaTestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info", HandleInfo, SEC_GAMEMASTER, Console::No },
            { "state", HandleState, SEC_GAMEMASTER, Console::No },
            { "geyser", HandleGeyser, SEC_GAMEMASTER, Console::No },
            { "breath", HandleBreath, SEC_GAMEMASTER, Console::No },
            { "coldsnap", HandleColdSnap, SEC_GAMEMASTER, Console::No },
            { "slam", HandleSlam, SEC_GAMEMASTER, Console::No },
            { "flood", HandleFlood, SEC_GAMEMASTER, Console::No },
            { "ebb", HandleEbb, SEC_GAMEMASTER, Console::No },
            { "freeze", HandleFreeze, SEC_GAMEMASTER, Console::No },
            { "enrage", HandleEnrage, SEC_GAMEMASTER, Console::No },
            { "surface", HandleSurface, SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_gahzranka_rework()
{
    if (kWave2Bound)
        RegisterDungeonReworkCreatureAI(boss_gahzranka_rework, ZulGurubRework::kInstanceScriptName);
    // The lure's script is bound with the boss (wave 2: gahzranka.py rebinds 24325); never registered before that, so
    // no script name waits unbound at boot.
    if (kWave2Bound)
        RegisterSpellScript(spell_zg_pagles_point_cast);
    ZgTest::RegisterBoss(kKey, GahzrankaTestCommands());
}
