/*
 * mod-dungeon-bosses, Zul'Gurub D8: The Edge of Madness (boss_edge_of_madness_rework; creatures 15082 to 15085), The
 * Four Madnesses (SPEC docs/dungeons/zul-gurub-rework.md "## The Edge of Madness (optional)", EM1-EM17, rulings 6 and
 * 117-119; HANDOFF section 3.7.8, section 7 #17 A, Df-12, Df-16, Df-17, Df-32, Df-36). The raid boss frame
 * (DungeonKit::RaidBossAI) owns the count, the health per player, the test knobs, the pull and kill lines, the loot
 * count and the one end order; this file runs the encounter. Every number is EdgeOfMadnessLogic.h's.
 *
 * One body, many forms, then many bodies:
 *   normal   the summoned body (15082) is the whole encounter: every 45 s the brazier flares and the next champion
 *            takes it (UpdateEntry, the Dathrohan precedent: the AI stays, the health and the threat list are kept;
 *            the frame's max health is put back after each change), 3 s with no attacks, then the new kit; Gri'lek,
 *            Hazza'rah, Renataki, Wushoolay and round again. Only the Lightning Clouds outlast their form (ruling
 *            118).
 *   heroic   the summoned body is Gri'lek and carries the frame; the other three stand as their own bodies (301473-
 *            301475, npc_zg_edge_champion), summoned by it at its home and despawned with its fight. Every kit runs on
 *            its own clock; Hazza'rah and Renataki are tanked at their spots, Wushoolay stands at the brazier with no
 *            target and casts, Gri'lek chases without a break. A death gives every survivor a stack of Madness and
 *            leaves its signature running (Gri'lek: Iron Blood and every survivor's Ground Tremor; Hazza'rah: the Sleep
 *            from the brazier; Renataki: Thousand Blades from every survivor in turn; Wushoolay: the clouds). Gri'lek's
 *            body cannot die while another stands: a lethal blow lays it down (1 health, passive, not selectable, the
 *            dead look) and it dies for real with the last one, so the corpse that carries the loot and the kill is the
 *            frame's (STAGE-D8 report, decision 1).
 *
 *   EM1  the forms         normal: every 45 s, fixed order, the flare (SV 7059) and the champion's yell
 *   EM2  Avatar            Gri'lek walks at one player for 15 s (three a form; H without a break) at half a player's
 *                          run (the core's fixate: no tank holds him); what he reaches takes 90% (H: killed) and is
 *                          thrown 20 yd toward the brazier. Bots: the prey keeps out of a ring on him and runs from
 *                          the raid (a RunOut)
 *   EM3  Entangling Roots  5 s into each chase on the prey, Magic (the dispel list), until the chase ends
 *   EM4  Ground Tremor     every 12 s, 2 s warning, 15 yd on the caster, 40% and a 2 s stun
 *   EM5  Sweeping Strikes  his swings land on the two players nearest him (the tanks walk with him)
 *   EM6  Sleep and Lucid   1 Lucid per 5, 3 s later everyone else asleep up to 10 s (H: until woken); a Lucid wakes
 *                          a sleeper within 3 yd. Bots: a Stack on each sleeper for the Lucid
 *   EM7  Illusions         1 per 5 a Sleep from a ring 35-40 yd out on the terrace (section 7 #17 A), walking at the
 *                          sleepers; one reaching a sleeper hits for 60% and fades (5,000 flat; the bots' kill order)
 *   EM8  Chain Burn        a 2.5 s Shadow cast every 15 s, mana off three players; interrupt (the kick list)
 *   EM9  Thousand Blades   every 15 s on 1 per 3, 2 s warning, 30% (H 40%) to them and within 5 yd (a Spread)
 *   EM10 Ambush            every 20 s he vanishes 3 s and lands on a marked player: 50% (H 70%) within 8 yd (a RunOut)
 *   EM11 Gouge             2 s on his tank as he lands; the other tank takes him (the event taunt swap; H the tanks
 *                          trade champions)
 *   EM12 Lightning Cloud   every 15 s, 1 per 5 on players' spots, 2 s warning, 8 yd, 20% (H 30%) a second for 30 s
 *                          (one ZoneSet; the cloud's look on a stalker, effect 27 at 8 yd)
 *   EM13 Forked Lightning  every 12 s a 2 s bar at a random player, a 40 yd cone, 50% (H 70%)
 *   EM14 Chain Lightning   every 10 s, 15% (H 20%) to everyone fighting
 *   EM15 Shared madness    (H) a champion within 15 yd of another deals 50% more damage
 *   EM16 Madness, legacies (H) as above
 *   EM17 the hard enrage   6:45: +300% damage done
 *   Earth Shock            the stock spell 24685 on Hazza'rah's tank every 8 s (kept as it is, rule 22)
 *
 * The brazier (go_zg_edge_brazier, Df-16, Df-36): lighting it with the Gurubashi Mojo Madness goes through the
 * instance's one summon path (ZulGurubKit::SummonEncounter); a refused light changes nothing. The instance sends the
 * encounter credit (216040) when the slot goes DONE (Df-17): this file never sends it.
 *
 * Mirrored stock code (AGENTS.md credit rule): the four champions' kits (Avatar, Ground Tremor, Entangling Roots on
 * a chase, Sleep with the Nightmare Illusions, Chain Burn, Earth Shock, Thousand Blades, Vanish and Ambush, Gouge,
 * Lightning Cloud, Forked and Chain Lightning) and the brazier's summon are the behavior of src/server/scripts/
 * EasternKingdoms/ZulGurub/boss_grilek.cpp, boss_hazzarah.cpp, boss_renataki.cpp, boss_wushoolay.cpp and
 * instance_zulgurub.cpp go_brazier_of_madness (git blame -w: Yehonal, UltraNix, Kargatum, bash, Maelthyr, Kitzunu,
 * Francesco Borzi, Winfidonarleyan, Nefertumm, blinkysc, Tereneckla, Angelo Venturini; AzerothCore), rewritten on the
 * raid frame with new values. No line is copied.
 */

#include "Chat.h"
#include "ChatCommand.h"
#include "Containers.h"
#include "Creature.h"
#include "CreatureScript.h"
#include "DungeonKit.h"
#include "DungeonKitArena.h"
#include "ArenaGuard.h"
#include "DungeonKitRaid.h"
#include "EdgeOfMadnessLogic.h"
#include "GameObject.h"
#include "GameObjectAI.h"
#include "GameObjectScript.h"
#include "InstanceScript.h"
#include "Map.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "ScriptedCreature.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include "ZulGurubKit.h"
#include "ZulGurubRework.h"
#include "ZulGurubTestCommand.h"
#include <algorithm>
#include <array>
#include <limits>
#include <optional>
#include <string>
#include <vector>

using namespace Acore::ChatCommands;
using namespace ZulGurubRework;
using namespace ZgEdge;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;

namespace
{
    uint32 constexpr kNever = std::numeric_limits<uint32>::max();

    // The raid's loot (WP L-2): max(1, floor(held / 5)) distinct items of this pool at OnKill, the Normal pool or the
    // Heroic pool (reference_loot_template; apps/dbc-tools/source/items/zul_gurub_loot.py).
    uint32 constexpr kLootListNormal = 1700916;
    uint32 constexpr kLootListHeroic = 1700917;

    uint8 constexpr kSchoolPhysical = 0;
    uint8 constexpr kSchoolNature = 3;
    uint32 constexpr kIdleCheckMs = 2000;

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

    char const* KeyOf(Champion c)
    {
        return kChampionKeys[Index(c)];
    }

    Position PosOf(Point3 const& p)
    {
        return Position(p.x, p.y, p.z, p.o);
    }

    // The terrace (NM 8): the bots' bounds for every spot the registry picks.
    BossMechanics::SpotBounds const& Terrace()
    {
        static BossMechanics::SpotBounds const bounds = BossMechanics::SpotBounds().Circle(
            Position(kCentroid.x, kCentroid.y, kCentroid.z), kTerraceRadiusYd, kTerraceZMin, kTerraceZMax);
        return bounds;
    }

    // The leash: the whole terrace and its exits. No switch to an inside target (Gri'lek's chase is a fixate) and a
    // long grace: only dragging the body away resets the encounter.
    DungeonKit::Arena TerraceArena()
    {
        return DungeonKit::Arena(DungeonKit::ArenaRegion::Circle(DungeonKit::Vec2{ kCentroid.x, kCentroid.y },
            kArenaRadiusYd, kTerraceZMin, kTerraceZMax));
    }

    DungeonKit::ArenaGuardOptions TerraceLeash()
    {
        DungeonKit::LeashSpec spec;
        spec.bossGraceMs = 10000;
        spec.noTargetInsideMs = 15000;
        spec.switchToInside = false;
        return DungeonKit::LeashPreset("zg edge arena", spec);
    }

    BossMechanics::Eligibility Only(GuidSet const& players)
    {
        BossMechanics::Eligibility e;
        e.carriers = players;
        e.playersOnly = true;
        return e;
    }

    // A pending landing (the blades' own targets, the Ambush mark): the script hits them when the shape resolves.
    struct Landing
    {
        uint32 at = kNever;
        Champion by = Champion::Renataki;
        std::vector<ObjectGuid> targets;
    };

    struct Sleeper
    {
        ObjectGuid player;
        MechanicHandle stack;
    };

    struct CloudLook
    {
        uint32 at = 0;
        Position spot;
    };

    // Everything one fight owns (RB-1: reset as one value at the pull and at the end; nothing is saved, RB-2).
    struct FightState
    {
        bool heroic = false;
        uint32 alive = kAllAlive;           // heroic: a bit per living champion (Gri'lek's off once his body is down)
        bool fallen = false;                // heroic: the frame's body lies down while others stand

        // normal: the form in force
        uint32 formIndex = 0;
        Champion form = Champion::Grilek;
        uint32 formStart = 0;
        uint32 pauseUntil = 0;
        uint32 formBeat = 0;                // the beat index of each kit inside the form is derived from the clocks

        // EM2 / EM3 / EM5 Gri'lek
        uint32 chaseAt = kNever;
        uint32 chaseEnd = kNever;
        uint32 rootsAt = kNever;
        ObjectGuid prey;
        MechanicHandle avatarZone;
        MechanicHandle preyRun;
        uint32 catchCheckAt = 0;
        uint32 sweepAt = kNever;
        // EM4: one clock per caster (heroic legacy: every survivor)
        std::array<uint32, kChampions> tremorAt{ { kNever, kNever, kNever, kNever } };

        // EM6 / EM7 Hazza'rah
        uint32 lucidAt = kNever;
        uint32 sleepAt = kNever;
        GuidSet lucid;
        std::vector<Sleeper> sleepers;
        std::vector<ObjectGuid> illusions;
        uint32 wakeCheckAt = 0;
        uint32 sleepRound = 0;
        // EM8 / Earth Shock
        uint32 chainBurnAt = kNever;
        uint32 earthShockAt = kNever;

        // EM9 / EM10 / EM11 Renataki
        uint32 bladesAt = kNever;
        uint32 bladesTurn = 0;
        std::vector<Landing> landings;
        uint32 ambushAt = kNever;
        uint32 ambushLandAt = kNever;
        ObjectGuid ambushMark;
        ObjectGuid ambushTank;

        // EM12 / EM13 / EM14 Wushoolay
        uint32 cloudAt = kNever;
        MechanicHandle cloudSet;
        std::vector<CloudLook> cloudLooks;
        uint32 forkedAt = kNever;
        uint32 chainAt = kNever;

        // EM17
        uint32 enrageAt = Tune::kEnrageMs;
        bool enraged = false;

        uint32 parkAt = 0;
        std::vector<MechanicHandle> parks;
        std::vector<MechanicHandle> tracked;

        // counts (the kill line, `.dbtest zg edge state`; SIM and the clears read the per-mechanic lines)
        uint32 forms = 0;
        uint32 chases = 0;
        uint32 catches = 0;
        uint32 tremors = 0;
        uint32 sleeps = 0;
        uint32 slept = 0;
        uint32 woken = 0;
        uint32 illusionsRisen = 0;
        uint32 illusionsHit = 0;
        uint32 burns = 0;
        uint32 burnsKicked = 0;
        uint32 blades = 0;
        uint32 ambushes = 0;
        uint32 clouds = 0;
        uint32 forked = 0;
        uint32 chains = 0;
        uint32 deaths = 0;
    };
}

struct boss_edge_of_madness_rework : public DungeonKit::RaidBossAI
{
    explicit boss_edge_of_madness_rework(Creature* creature) : RaidBossAI(creature, kSlot, MakeSpec())
    {
        _arena.Configure(TerraceArena(), TerraceLeash());
    }

    static DungeonKit::RaidBossSpec MakeSpec()
    {
        DungeonKit::RaidBossSpec spec;
        spec.dungeon = kLogDungeon;
        spec.key = kKey;
        spec.healthPerPlayer = Tune::kHealthPerPlayer;
        spec.heroicHealthPerPlayer = Tune::kHeroicHealthPerPlayer;
        // The players' auras of the fight (stripped map-wide at its end by the frame).
        spec.fightAuras = { SPELL_PREY, SPELL_ROOTS, SPELL_TREMOR_STUN, SPELL_LUCID, SPELL_SLEEP, SPELL_GOUGE };
        return spec;
    }

    static boss_edge_of_madness_rework* Of(Unit* unit)
    {
        Creature* c = unit ? unit->ToCreature() : nullptr;
        if (!c || !c->IsAIEnabled)
            return nullptr;
        return dynamic_cast<boss_edge_of_madness_rework*>(c->AI());
    }

    // The encounter's body of `obj`'s instance (its slot's guid), else nullptr.
    static boss_edge_of_madness_rework* InInstanceOf(WorldObject* obj)
    {
        InstanceScript* instance = obj ? ZulGurubKit::ZgInstance(obj) : nullptr;
        if (!instance)
            return nullptr;
        return Of(ObjectAccessor::GetCreature(*obj, instance->GetGuidData(kSlot)));
    }

    // ---- calls from the other units (npc_zg_edge_champion, npc_zg_edge_illusion, the brazier, Chain Burn) ----------

    // A heroic body was pulled first: the frame takes the fight.
    void BodyEngaged(Unit* who)
    {
        if (InFight() || !me->IsAlive() || me->IsInEvadeMode())
            return;
        Player* player = who ? who->GetCharmerOrOwnerPlayerOrPlayerItself() : nullptr;
        PullNow(player && player->IsAlive() ? player : nullptr);
    }

    bool HoldsBody(Creature const* body) const
    {
        if (!body)
            return false;
        std::optional<Champion> const c = ChampionOfEntry(body->GetEntry());
        if (!c)
            return false;
        // Wushoolay stands and casts (no threat list: SPEC "Heroic"); Renataki is away while he vanishes.
        if (*c == Champion::Wushoolay)
            return true;
        return *c == Champion::Renataki && _f.ambushLandAt != kNever;
    }

    void ChampionDied(Creature* body, Unit* killer)
    {
        if (!InFight() || !body)
            return;
        std::optional<Champion> const c = ChampionOfEntry(body->GetEntry());
        if (!c)
            return;
        Fall(*c, body, killer);
    }

    // An Illusion asks where to walk: the nearest sleeper (nullptr: nobody asleep, it fades).
    Player* NearestSleeper(Creature const* from)
    {
        Player* best = nullptr;
        float bestD = 0.f;
        for (Sleeper const& s : _f.sleepers)
        {
            Player* p = ObjectAccessor::GetPlayer(*me, s.player);
            if (!p || !p->IsAlive() || !p->HasAura(SPELL_SLEEP))
                continue;
            float const d = from->GetExactDist2d(p);
            if (!best || d < bestD)
            {
                best = p;
                bestD = d;
            }
        }
        return best;
    }

    void IllusionReached(Creature* illusion, Player* sleeper)
    {
        if (!InFight() || !illusion || !sleeper || !sleeper->IsAlive())
            return;
        HitPct(illusion, sleeper, SPELL_ILLUSION_HIT, Tune::kIllusionPct, Champion::Hazzarah);
        ++_f.illusionsHit;
        Log("illusion", Acore::StringFormat("reached={} hits={}", sleeper->GetName(), _f.illusionsHit));
    }

    // EM8: the bar finished (spell_zg_edge_chain_burn): mana off three mana users.
    void ChainBurnLanded(Unit* caster)
    {
        if (!InFight() || !caster)
            return;
        std::vector<Player*> users;
        for (Player* p : FightPlayers())
            if (p->GetMaxPower(POWER_MANA) > 0)
                users.push_back(p);
        Acore::Containers::RandomResize(users, Tune::kChainBurnTargets);
        uint32 burned = 0;
        for (Player* p : users)
        {
            int32 const mana = int32(float(p->GetMaxPower(POWER_MANA)) * Tune::kChainBurnManaPct / 100.f);
            p->ModifyPower(POWER_MANA, -mana);
            caster->CastSpell(p, SPELL_CHAIN_BURN_HIT, true);
            burned += uint32(mana);
        }
        ++_f.burns;
        LogCycle("chain-burn", Acore::StringFormat("landed n={} targets={} mana={}", _f.burns, users.size(), burned));
    }

    // EM8: a Chain Burn bar stopped (a kick): nothing it started needs undoing (rule 21), it is only counted.
    void ChainBurnKicked()
    {
        ++_f.burnsKicked;
        Log("chain-burn", Acore::StringFormat("stopped n={}", _f.burnsKicked));
    }

    // The brazier's light (go_zg_edge_brazier): the body just stood up.
    void BrazierLit()
    {
        Talk(TEXT_BRAZIER);
    }

    // ---- `.dbtest zg edge <sub>` ----

    bool TestForm(uint32 index)
    {
        if (!InFight() || _f.heroic || index >= kChampions)
            return false;
        _f.formStart = FightMs();
        BeginForm(static_cast<Champion>(index), FightMs(), true);
        return true;
    }
    bool TestChase() { return InFight() && (StartChase(FightMs()), true); }
    bool TestTremor() { return InFight() && Tremor(Champion::Grilek, Body(Champion::Grilek)); }
    bool TestSleep() { return InFight() && (MarkLucid(FightMs()), true); }
    bool TestBlades() { return InFight() && Blades(FightMs()); }
    bool TestAmbush() { return InFight() && Ambush(FightMs()); }
    bool TestCloud() { return InFight() && Clouds(FightMs()); }
    bool TestCone() { return InFight() && Forked(); }
    bool TestChain() { return InFight() && (ChainLightning(), true); }
    bool TestBurn() { return InFight() && ChainBurn(); }
    bool TestEnrage() { return InFight() && !_f.enraged && (HardEnrage(), true); }

    void PrintState(ChatHandler* handler)
    {
        uint32 const now = FightMs();
        handler->PSendSysMessage("edge: {} fight {}s {} held {} hp {:.1f}% entry {}", InFight() ? "in" : "out of",
            now / 1000, _f.heroic ? "heroic" : "normal", Held(), me->GetHealthPct(), me->GetEntry());
        if (DungeonKit::IsHeroicMap(me))
        {
            std::string bodies;
            for (Champion c : { Champion::Hazzarah, Champion::Renataki, Champion::Wushoolay })
            {
                Creature* body = me->GetMap()->GetCreature(_bodies[Index(c)]);
                bodies += Acore::StringFormat(" {}={}", KeyOf(c), body && body->IsAlive() ? "standing" : "-");
            }
            handler->PSendSysMessage("edge: bodies{} alive {:#x} fallen {} madness {}", bodies, _f.alive,
                _f.fallen ? 1 : 0, MadnessStacks(_f.alive));
        }
        else
            handler->PSendSysMessage("edge: form {} n={} since {}s pause {}", KeyOf(_f.form), _f.formIndex,
                (now - std::min(now, _f.formStart)) / 1000, Until(_f.pauseUntil, now));
        handler->PSendSysMessage("edge: chase {} roots {} lucid {} sleep {} burn {} shock {} blades {} ambush {} cloud "
            "{} cone {} chain {} enrage {}", Until(_f.chaseAt, now), Until(_f.rootsAt, now), Until(_f.lucidAt, now),
            Until(_f.sleepAt, now), Until(_f.chainBurnAt, now), Until(_f.earthShockAt, now), Until(_f.bladesAt, now),
            Until(_f.ambushAt, now), Until(_f.cloudAt, now), Until(_f.forkedAt, now), Until(_f.chainAt, now),
            _f.enraged ? std::string("on") : Until(_f.enrageAt, now));
        handler->PSendSysMessage("edge: forms {} chases {} catches {} tremors {} sleeps {} slept {} woken {} illusions "
            "{} (hit {}) burns {} (kicked {}) blades {} ambushes {} clouds {} cones {} chains {} deaths {}", _f.forms,
            _f.chases, _f.catches, _f.tremors, _f.sleeps, _f.slept, _f.woken, _f.illusionsRisen, _f.illusionsHit,
            _f.burns, _f.burnsKicked, _f.blades, _f.ambushes, _f.clouds, _f.forked, _f.chains, _f.deaths);
        handler->PSendSysMessage("edge: {}", StateLine());
    }

protected:
    // ---- the frame's hooks ------------------------------------------------------------------------------------------

    void OnReset() override
    {
        _idleMs = 0;
    }

    void UpdateIdle(uint32 diff) override
    {
        // Heroic: the three other bodies stand at their spots before the pull and after a wipe (Df-16: a free re-pull).
        _idleMs += diff;
        if (_idleMs < kIdleCheckMs)
            return;
        _idleMs = 0;
        if (!me->IsAlive() || me->IsInEvadeMode() || me->IsInCombat() || !DungeonKit::IsHeroicMap(me))
            return;
        if (instance && ZulGurubKit::SlotState(instance, kSlot) == DungeonKit::State::Done)
            return;
        StandBodies();
    }

    void OnPull(Unit* /*who*/) override
    {
        _f = FightState{};
        _f.heroic = RaidBossAI::Heroic();
        _arena.Engage(me);
        me->SetReactState(REACT_AGGRESSIVE);

        // EM12: one ZoneSet holds every Lightning Cloud (the percent by difficulty; Madness does not reach it: STAGE-D8
        // designer question 6).
        {
            float const pct = CloudPct(_f.heroic);
            MechanicRef ref = Mechanic::ZoneSet(me, BossMechanics::ZoneSets::Spec().Tick(Ms(Tune::kCloudTickMs)));
            ref.Damage(pct).TankDamage(pct).School(kSchoolNature).Spell(SPELL_CLOUD_TICK)
                .Tag(TAG_CLOUD);
            _f.cloudSet = ref.Handle();
        }

        if (_f.heroic)
        {
            StandBodies();
            for (Champion c : { Champion::Hazzarah, Champion::Renataki, Champion::Wushoolay })
                if (Creature* body = Body(c))
                {
                    DungeonKit::RaidCount::ApplyHealth(body,
                        DungeonKit::RaidCount::HealthFor(Held(), PerPlayerHealth()));
                    body->SetFullHealth();
                    DoZoneInCombat(body);
                }
            if (Creature* wush = Body(Champion::Wushoolay))
                wush->SetReactState(REACT_PASSIVE);
            ScheduleHeroic();
            Talk(TEXT_FORM);
        }
        else
        {
            _f.formStart = 0;
            BeginForm(Champion::Grilek, 0, false);
        }
        RefreshDescriptor();
        RenewParks();
        Log("plan", Acore::StringFormat("mode={} lucid={} illusions={} blades={} clouds={} enrage={}s",
            _f.heroic ? "heroic" : "normal", PerK(Held(), Tune::kLucidPerK), PerK(Held(), Tune::kIllusionPerK),
            PerK(Held(), Tune::kBladesPerK), PerK(Held(), Tune::kCloudPerK), _f.enrageAt / 1000));
    }

    void OnFightEnd(DungeonKit::Raid::FightEnd why) override
    {
        bool const died = why == DungeonKit::Raid::FightEnd::Kill;
        EndChase();
        WakeAll("end");
        for (MechanicHandle h : { _f.cloudSet, _f.avatarZone, _f.preyRun })
            if (h)
                Mechanic::Cancel(me, h);
        for (MechanicHandle h : _f.parks)
            Mechanic::Cancel(me, h);
        for (MechanicHandle h : _f.tracked)
            Mechanic::Cancel(me, h);
        Unvanish(Body(Champion::Renataki));
        StandUp();
        me->SetVisible(true);
        me->RemoveUnitFlag(UNIT_FLAG_NOT_SELECTABLE);
        me->GetThreatMgr().ClearFixate();
        for (uint32 spell : { uint32(SPELL_AVATAR), uint32(SPELL_MADNESS), uint32(SPELL_SHARED_MADNESS),
            uint32(SPELL_IRON_BLOOD), uint32(SPELL_HARD_ENRAGE) })
            me->RemoveAurasDueToSpell(spell);
        // Normal: the body is Gri'lek again for the next pull (Df-16: it waits at its home).
        if (!died && me->GetEntry() != NPC_GRILEK)
            me->UpdateEntry(NPC_GRILEK);
        // Gri'lek's Avatar half speed goes with the fight (R-W2-A n2: a heroic wipe, or a normal one in his form,
        // kept it on the walk home; UpdateEntry resets it only on a form change).
        me->SetSpeed(MOVE_RUN, me->GetCreatureTemplate()->speed_run);
        me->SetReactState(REACT_AGGRESSIVE);
        _arena.Reset();
        Log("end", Acore::StringFormat("why={} mode={} forms={} chases={} catches={} sleeps={} woken={} illusions={} "
            "blades={} ambushes={} clouds={} cones={} chains={} deaths={}", DungeonKit::Raid::FightEndName(why),
            _f.heroic ? "heroic" : "normal", _f.forms, _f.chases, _f.catches, _f.sleeps, _f.woken, _f.illusionsRisen,
            _f.blades, _f.ambushes, _f.clouds, _f.forked, _f.chains, _f.deaths));
        _f = FightState{};
        _bodies = {};
        _idleMs = 0;
    }

    void OnKill(Unit* /*killer*/) override
    {
        // Heroic: the last one standing falls (a body laid down earlier spoke as it fell).
        if (_f.heroic && Alive(Champion::Grilek))
            Talk(TEXT_DEATH);
        // The Edge's one list (ruling 147), on the corpse of whichever body died last; rule 1: loot adds only here.
        AddLoot(RaidBossAI::Heroic() ? kLootListHeroic : kLootListNormal);  // rule 1: the one allowed loot add
    }

    void OnSpellFailed(SpellInfo const* spell) override
    {
        if (spell && spell->Id == SPELL_CHAIN_BURN)
            ChainBurnKicked();
    }

    std::string KillDetail() const override
    {
        return Acore::StringFormat("mode={} entry={} forms={} deaths={} catches={} illusions_hit={}",
            _f.heroic ? "heroic" : "normal", me->GetEntry(), _f.forms, _f.deaths, _f.catches, _f.illusionsHit);
    }

    std::string PullDetail() const override
    {
        return Acore::StringFormat("mode={}", DungeonKit::IsHeroicMap(me) ? "four-bodies" : "one-body");
    }

    bool ZoneSummon(Creature* summon) const override
    {
        return summon && summon->GetEntry() != NPC_CLOUD;
    }

    void OnSummoned(Creature* summon) override
    {
        if (!summon)
            return;
        if (summon->GetEntry() == NPC_ILLUSION)
            ApplyAddHealth(summon, Tune::kIllusionHealth);
    }

    void DamageTaken(Unit* attacker, uint32& damage, DamageEffectType type, SpellSchoolMask mask) override
    {
        RaidBossAI::DamageTaken(attacker, damage, type, mask);
        if (!InFight() || !_f.heroic)
            return;
        if (_f.fallen)
        {
            damage = 0;
            return;
        }
        // Heroic: the frame's body never dies while another champion stands; it lies down instead.
        if (damage >= me->GetHealth() && (_f.alive & ~(1u << Index(Champion::Grilek))))
        {
            damage = me->GetHealth() > 1 ? me->GetHealth() - 1 : 0;
            Fall(Champion::Grilek, me, attacker);
        }
    }

    void OnBeat() override
    {
        uint32 const now = FightMs();
        if (!_f.enraged && now >= _f.enrageAt)
            HardEnrage();
        if (_f.heroic)
            UpdateShared();
        if (now >= _f.parkAt)
            RenewParks();
    }

    void UpdateFight(uint32 diff) override
    {
        if (!_f.fallen && !_arena.Update(me, diff))
            return;
        uint32 const now = FightMs();

        if (!_f.heroic)
            UpdateForm(now);

        UpdateLandings(now);
        UpdateClouds(now);
        UpdateSleep(now);
        UpdateChase(now);
        UpdateAmbush(now);

        bool const paused = !_f.heroic && now < _f.pauseUntil;
        if (!paused)
        {
            UpdateGrilek(now);
            UpdateHazzarah(now);
            UpdateRenataki(now);
            UpdateWushoolay(now);
        }

        // Melee: the tanked forms swing; Gri'lek's swings are Sweeping Strikes; nothing in the pause or down.
        if (_f.fallen || paused || _f.ambushLandAt != kNever || me->HasUnitState(UNIT_STATE_CASTING))
            return;
        bool const swings = !_f.heroic && _f.form != Champion::Grilek;
        if (swings)
            DoMeleeAttackIfReady();
    }

private:
    // ---- bodies -----------------------------------------------------------------------------------------------------

    // The unit acting as `c`: heroic, its own body (Gri'lek is this one); normal, this body while it wears `c`.
    Creature* Body(Champion c) const
    {
        if (c == Champion::Grilek)
            return (!_f.heroic && InFight() && _f.form != Champion::Grilek) ? nullptr : me;
        if (!DungeonKit::IsHeroicMap(me))
            return (InFight() && _f.form == c) ? me : nullptr;
        Creature* body = me->GetMap()->GetCreature(_bodies[Index(c)]);
        return body && body->IsAlive() ? body : nullptr;
    }

    bool Alive(Champion c) const
    {
        return (_f.alive >> Index(c)) & 1u;
    }

    // Heroic: the three other bodies at their spots (summoned by this body: its summons list despawns them at every
    // end of the fight).
    void StandBodies()
    {
        static Point3 const spots[kChampions] = { kBrazier, kHazzarahSpot, kRenatakiSpot, kWushoolaySpot };
        for (Champion c : { Champion::Hazzarah, Champion::Renataki, Champion::Wushoolay })
        {
            Creature* body = me->GetMap()->GetCreature(_bodies[Index(c)]);
            if (body && body->IsAlive())
                continue;
            if (body)
                body->DespawnOrUnsummon();
            Point3 const& at = spots[Index(c)];
            if (Creature* summon = me->SummonCreature(kHeroicEntry[Index(c)], PosOf(at), TEMPSUMMON_MANUAL_DESPAWN))
                _bodies[Index(c)] = summon->GetGUID();
        }
    }

    // A player of the fight: alive, on the terrace (rule 14: raid-wide picks skip players outside the room).
    std::vector<Player*> FightPlayers() const
    {
        std::vector<Player*> out;
        for (auto const& ref : me->GetMap()->GetPlayers())
        {
            Player* p = ref.GetSource();
            if (!p || !p->IsInWorld() || !p->IsAlive() || p->IsGameMaster())
                continue;
            if (Dist2d(p->GetPositionX(), p->GetPositionY(), kBrazier.x, kBrazier.y) > kFightRangeYd
                || std::fabs(p->GetPositionZ() - kBrazier.z) > kFightZToleranceYd)
                continue;
            out.push_back(p);
        }
        return out;
    }

    std::vector<Player*> Pick(std::vector<Player*> pool, uint32 count) const
    {
        Acore::Containers::RandomResize(pool, count);
        return pool;
    }

    Player* PickOne(ObjectGuid exclude = ObjectGuid::Empty) const
    {
        std::vector<Player*> pool;
        for (Player* p : FightPlayers())
            if (p->GetGUID() != exclude)
                pool.push_back(p);
        if (pool.empty())
            return nullptr;
        return Acore::Containers::SelectRandomContainerElement(pool);
    }

    // The damage multiplier of `c`'s hits (EM15, EM16, EM17).
    float Mult(Champion c) const
    {
        if (!_f.heroic)
            return DamageMultiplier(0, false, _f.enraged);
        Creature* body = Body(c);
        bool const shared = body && body->HasAura(SPELL_SHARED_MADNESS);
        return DamageMultiplier(MadnessStacks(_f.alive), shared, _f.enraged);
    }

    // A script hit: `pct` of the reference row (the tank row on a tank) times the champion's multiplier, from
    // `source` (the frame when the source is gone).
    void HitPct(Unit* source, Unit* target, uint32 spellId, float pct, Champion by)
    {
        if (!target || !target->IsAlive())
            return;
        if (!source || !source->IsAlive())
            source = me;
        uint32 const damage = DungeonKit::RefFlatOn(me, target, pct * Mult(by));
        int32 const bp = int32(std::min<uint32>(damage, uint32(std::numeric_limits<int32>::max())));
        source->CastCustomSpell(target, spellId, &bp, nullptr, nullptr, true);
    }

    // ---- EM1 the forms (normal) ------------------------------------------------------------------------------------

    void UpdateForm(uint32 now)
    {
        uint32 const index = FormIndexAt(now);
        if (index == _f.formIndex)
            return;
        _f.formIndex = index;
        _f.formStart = FormStartMs(index);
        BeginForm(FormAt(now), now, false);
    }

    // The next champion takes the body: the old form's state ends (only its clouds outlast it), UpdateEntry keeps
    // the threat list and the AI; the frame's max health and the health are put back as they were.
    void BeginForm(Champion form, uint32 now, bool test)
    {
        EndFormKit();
        bool const change = me->GetEntry() != kStockEntry[Index(form)];
        if (change)
        {
            uint32 const health = me->GetHealth();
            uint32 const maxHealth = me->GetMaxHealth();
            me->InterruptNonMeleeSpells(false);
            me->UpdateEntry(kStockEntry[Index(form)]);
            DungeonKit::RaidCount::ApplyHealth(me, maxHealth);
            me->SetHealth(std::min(health, me->GetMaxHealth()));
            me->SetReactState(REACT_AGGRESSIVE);
        }
        _f.form = form;
        ++_f.forms;
        DoCastSelf(SPELL_FORM_FLASH, true);
        Talk(TEXT_FORM);
        uint32 const start = _f.formStart;
        _f.pauseUntil = (_f.forms > 1 || test) ? now + Tune::kPauseMs : now;
        auto at = [start](Beat const& beat) { return start + beat.firstMs; };
        switch (form)
        {
            case Champion::Grilek:
                DoCastSelf(SPELL_AVATAR, true);
                DungeonKit::SetRunSpeedPct(me, Tune::kAvatarRunPct);
                _f.chaseAt = std::max(at(NormalBeats::kChase), _f.pauseUntil);
                _f.tremorAt[Index(Champion::Grilek)] = std::max(at(NormalBeats::kTremor), _f.pauseUntil);
                _f.sweepAt = _f.pauseUntil;
                break;
            case Champion::Hazzarah:
                _f.earthShockAt = std::max(at(NormalBeats::kEarthShock), _f.pauseUntil);
                _f.chainBurnAt = std::max(at(NormalBeats::kChainBurn), _f.pauseUntil);
                _f.lucidAt = std::max(at(NormalBeats::kLucid), _f.pauseUntil);
                _f.sleepRound = 0;
                break;
            case Champion::Renataki:
                _f.bladesAt = std::max(at(NormalBeats::kBlades), _f.pauseUntil);
                _f.ambushAt = std::max(at(NormalBeats::kAmbush), _f.pauseUntil);
                break;
            case Champion::Wushoolay:
                _f.cloudAt = std::max(at(NormalBeats::kCloud), _f.pauseUntil);
                _f.forkedAt = std::max(at(NormalBeats::kForked), _f.pauseUntil);
                _f.chainAt = std::max(at(NormalBeats::kChain), _f.pauseUntil);
                break;
        }
        RefreshDescriptor();
        RenewParks();
        LogCycle("form", Acore::StringFormat("n={} champion={} entry={} max={}{}", _f.forms, KeyOf(form),
            me->GetEntry(), me->GetMaxHealth(), test ? " test=1" : ""));
    }

    // Normal: everything of the form ends with it but its clouds (ruling 118).
    void EndFormKit()
    {
        EndChase();
        WakeAll("form");
        _f.chaseAt = _f.rootsAt = _f.sweepAt = kNever;
        _f.tremorAt.fill(kNever);
        _f.lucidAt = _f.sleepAt = _f.chainBurnAt = _f.earthShockAt = kNever;
        _f.bladesAt = _f.ambushAt = kNever;
        _f.forkedAt = _f.chainAt = kNever;
        _f.landings.clear();
        if (_f.ambushLandAt != kNever)
            Unvanish(me);
        _f.ambushLandAt = kNever;
        for (MechanicHandle h : _f.tracked)
            Mechanic::Cancel(me, h);
        _f.tracked.clear();
        me->RemoveAurasDueToSpell(SPELL_AVATAR);
    }

    // ---- heroic schedule -------------------------------------------------------------------------------------------

    void ScheduleHeroic()
    {
        _f.chaseAt = Tune::kHeroicFirstChaseMs;
        _f.sweepAt = Tune::kHeroicFirstChaseMs;
        _f.tremorAt[Index(Champion::Grilek)] = Tune::kHeroicTremorFirstMs;
        _f.lucidAt = Tune::kHeroicSleepFirstMs;
        _f.chainBurnAt = Tune::kHeroicChainBurnFirstMs;
        _f.earthShockAt = Tune::kHeroicEarthShockFirstMs;
        _f.bladesAt = Tune::kHeroicBladesFirstMs;
        _f.ambushAt = Tune::kHeroicAmbushFirstMs;
        _f.cloudAt = Tune::kHeroicCloudFirstMs;
        _f.forkedAt = Tune::kHeroicForkedFirstMs;
        _f.chainAt = Tune::kHeroicChainFirstMs;
        DoCastSelf(SPELL_AVATAR, true);
        DungeonKit::SetRunSpeedPct(me, Tune::kAvatarRunPct);
    }

    bool Runs(Kit kit) const
    {
        if (!_f.heroic)
            return _f.form == OwnerOf(kit);
        return KitRuns(kit, _f.alive);
    }

    // ---- EM2 / EM3 / EM4 / EM5 Gri'lek -----------------------------------------------------------------------------

    void UpdateGrilek(uint32 now)
    {
        if (Runs(Kit::Chase) && !_f.fallen)
        {
            if (now >= _f.chaseAt && _f.chaseEnd == kNever)
                StartChase(now);
            if (now >= _f.sweepAt)
            {
                Sweep();
                _f.sweepAt = now + Tune::kSweepEveryMs;
            }
        }
        // EM4: Gri'lek while he stands; once he is down (heroic) every survivor on its own clock.
        for (Champion c : { Champion::Grilek, Champion::Hazzarah, Champion::Renataki, Champion::Wushoolay })
        {
            uint32& at = _f.tremorAt[Index(c)];
            if (at == kNever || now < at)
                continue;
            at = now + Tune::kTremorEveryMs;
            if (_f.heroic && !Alive(c))
            {
                at = kNever;
                continue;
            }
            Tremor(c, Body(c));
        }
    }

    void StartChase(uint32 now)
    {
        EndChase();
        Player* prey = PickOne(_f.prey);
        if (!prey)
        {
            _f.chaseAt = now + 1000;
            return;
        }
        uint32 length = Tune::kChaseMs;
        if (!_f.heroic)
            length = std::min(length, _f.formStart + Tune::kFormMs - std::min(now, _f.formStart + Tune::kFormMs));
        _f.prey = prey->GetGUID();
        _f.chaseEnd = now + length;
        _f.chaseAt = now + length;
        _f.rootsAt = now + Tune::kRootsAfterMs;
        _f.catchCheckAt = now;
        ++_f.chases;
        me->AddThreat(prey, 1.f);
        me->GetThreatMgr().FixateTarget(prey);
        AttackStart(prey);
        me->AddAura(SPELL_PREY, prey);
        Talk(TEXT_CHASE, prey);
        GuidSet const only{ prey->GetGUID() };
        MechanicRef zone = Mechanic::Circle(me, me, Tune::kAvatarZoneYd, Ms(500));
        if (zone.IsValid())
        {
            zone.Persistent(Ms(length), Ms(0)).Eligible(Only(only)).Tag(TAG_AVATAR);
            _f.avatarZone = zone.Handle();
        }
        MechanicRef run = Mechanic::RunOut(me, prey, Tune::kPreyRunYd, Ms(length));
        if (run.IsValid())
        {
            run.Targets(only).Within(Terrace()).NoTelegraph().Tag(TAG_PREY_RUN);
            _f.preyRun = run.Handle();
        }
        LogCycle("chase", Acore::StringFormat("n={} prey={} for={}s", _f.chases, prey->GetName(), length / 1000));
    }

    void EndChase()
    {
        if (Player* prey = _f.prey ? ObjectAccessor::GetPlayer(*me, _f.prey) : nullptr)
        {
            prey->RemoveAurasDueToSpell(SPELL_PREY);
            prey->RemoveAurasDueToSpell(SPELL_ROOTS);
        }
        for (MechanicHandle* h : { &_f.avatarZone, &_f.preyRun })
            if (*h)
            {
                Mechanic::Cancel(me, *h);
                *h = MechanicHandle{};
            }
        me->GetThreatMgr().ClearFixate();
        _f.chaseEnd = kNever;
        _f.rootsAt = kNever;
    }

    void UpdateChase(uint32 now)
    {
        if (_f.chaseEnd == kNever)
            return;
        Player* prey = ObjectAccessor::GetPlayer(*me, _f.prey);
        if (!prey || !prey->IsAlive() || _f.fallen)
        {
            EndChase();
            if (_f.heroic)
                _f.chaseAt = now;
            return;
        }
        if (now >= _f.chaseEnd)
        {
            EndChase();
            return;
        }
        if (now >= _f.rootsAt)
        {
            _f.rootsAt = kNever;
            me->CastSpell(prey, SPELL_ROOTS, true);
            Log("roots", Acore::StringFormat("on={}", prey->GetName()));
        }
        if (now < _f.catchCheckAt)
            return;
        _f.catchCheckAt = now + Tune::kCatchCheckMs;
        if (!me->IsWithinMeleeRange(prey))
            return;
        // EM2: caught: 90% (H killed) and thrown 20 yd toward the brazier.
        ++_f.catches;
        HitPct(me, prey, SPELL_CATCH_HIT, CatchPct(_f.heroic), Champion::Grilek);
        if (prey->IsAlive())
        {
            Push const from = ThrowOrigin(prey->GetPositionX(), prey->GetPositionY(), me->GetPositionX(),
                me->GetPositionY());
            prey->KnockbackFrom(from.x, from.y, Tune::kThrowSpeedXY, Tune::kThrowSpeedZ);
        }
        LogCycle("catch", Acore::StringFormat("n={} prey={} alive={}", _f.catches, prey->GetName(),
            prey->IsAlive() ? 1 : 0));
        EndChase();
        // Heroic: a new prey at once; normal: the next chase at its beat.
        if (_f.heroic)
            _f.chaseAt = now;
    }

    // EM5: a swing on each of the two players nearest him (the prey is the chase's).
    void Sweep()
    {
        std::vector<Player*> near;
        for (Player* p : FightPlayers())
            if (p->GetGUID() != _f.prey && me->GetExactDist2d(p) <= Tune::kSweepRangeYd)
                near.push_back(p);
        std::sort(near.begin(), near.end(), [this](Player const* a, Player const* b)
        {
            return me->GetExactDist2d(a) < me->GetExactDist2d(b);
        });
        if (near.size() > Tune::kSweepTargets)
            near.resize(Tune::kSweepTargets);
        for (Player* p : near)
            me->CastSpell(p, SPELL_SWEEP, true);
    }

    bool Tremor(Champion c, Creature* caster)
    {
        if (!caster || !caster->IsAlive() || (caster == me && _f.fallen))
            return false;
        float const pct = Tune::kTremorPct * Mult(c);
        MechanicRef ref = Mechanic::Circle(me, caster, Tune::kTremorRadiusYd, Ms(Tune::kTremorWarnMs));
        if (!ref.IsValid())
            return false;
        ref.Damage(pct).TankDamage(pct).School(kSchoolNature).Spell(SPELL_TREMOR_HIT).Rider(SPELL_TREMOR_STUN)
            .Within(Terrace()).Tag(TAG_TREMOR);
        _f.tracked.push_back(ref.Handle());
        ++_f.tremors;
        LogCycle("tremor", Acore::StringFormat("n={} by={} pct={:.0f}", _f.tremors, KeyOf(c), pct));
        return true;
    }

    // ---- EM6 / EM7 / EM8 Hazza'rah ---------------------------------------------------------------------------------

    void UpdateHazzarah(uint32 now)
    {
        if (Runs(Kit::Sleep) && now >= _f.lucidAt && _f.sleepAt == kNever)
            MarkLucid(now);
        if (Runs(Kit::ChainBurn))
        {
            if (now >= _f.chainBurnAt)
            {
                if (ChainBurn())
                    _f.chainBurnAt = now + Tune::kChainBurnEveryMs;
                else
                    _f.chainBurnAt = now + 1000;
            }
            if (now >= _f.earthShockAt)
            {
                Creature* body = Body(Champion::Hazzarah);
                if (body && body->GetVictim() && !body->HasUnitState(UNIT_STATE_CASTING))
                    body->CastSpell(body->GetVictim(), kStockEarthShock, true);
                _f.earthShockAt = now + Tune::kEarthShockEveryMs;
            }
        }
    }

    // EM6: the Lucid, then the Sleep 3 s later.
    void MarkLucid(uint32 now)
    {
        std::vector<Player*> awake;
        for (Player* p : FightPlayers())
            if (!p->HasAura(SPELL_SLEEP))
                awake.push_back(p);
        std::vector<Player*> const lucid = Pick(awake, PerK(Held(), Tune::kLucidPerK));
        uint32 const lucidMs = _f.heroic ? Tune::kHeroicLucidMs : Tune::kSleepWarnMs + Tune::kSleepMs;
        // A new Sleep's Lucid replace the last's.
        for (ObjectGuid const& g : _f.lucid)
            if (Player* p = ObjectAccessor::GetPlayer(*me, g))
                p->RemoveAurasDueToSpell(SPELL_LUCID);
        _f.lucid.clear();
        for (Player* p : lucid)
        {
            if (Aura* aura = me->AddAura(SPELL_LUCID, p))
            {
                aura->SetMaxDuration(int32(lucidMs));
                aura->SetDuration(int32(lucidMs));
            }
            _f.lucid.insert(p->GetGUID());
        }
        // Heroic sleepers have no timer: each one still asleep gets a new Stack naming this round's Lucid (R-W2-A
        // M1: the old one ran out with its round and named the old Lucid, so no bot would ever wake them).
        if (_f.heroic)
        {
            uint32 restacked = 0;
            for (Sleeper& s : _f.sleepers)
                if (Player* p = ObjectAccessor::GetPlayer(*me, s.player))
                    if (p->IsAlive() && p->HasAura(SPELL_SLEEP))
                    {
                        StackSleeper(s, p);
                        ++restacked;
                    }
            if (restacked)
                Log("lucid-restack", Acore::StringFormat("sleepers={} lucid={}", restacked, _f.lucid.size()));
        }
        Creature* speaker = Body(Champion::Hazzarah);
        if (speaker && speaker != me && speaker->IsAIEnabled)
            speaker->AI()->Talk(TEXT_SLEEP);
        else if (speaker == me)
            Talk(TEXT_SLEEP);
        else
            Talk(TEXT_BRAZIER_DREAM);
        _f.sleepAt = now + Tune::kSleepWarnMs;
        ++_f.sleepRound;
        if (_f.heroic)
            _f.lucidAt = now + Tune::kHeroicSleepEveryMs;
        else if (std::optional<uint32> next = BeatTime(NormalBeats::kLucid, _f.sleepRound,
            Tune::kSleepWarnMs + Tune::kSleepMs))
            _f.lucidAt = _f.formStart + *next;
        else
            _f.lucidAt = kNever;
        Log("lucid", Acore::StringFormat("n={} lucid={} sleep_in={}ms", _f.sleepRound, lucid.size(),
            Tune::kSleepWarnMs));
    }

    void UpdateSleep(uint32 now)
    {
        if (_f.sleepAt != kNever && now >= _f.sleepAt)
        {
            _f.sleepAt = kNever;
            Sleep(now);
        }
        if (_f.sleepers.empty() || now < _f.wakeCheckAt)
            return;
        _f.wakeCheckAt = now + Tune::kWakeCheckMs;
        // EM6: a Lucid within 3 yd wakes a sleeper; a sleeper whose Sleep ran out is gone from the list.
        std::vector<Player*> lucid;
        for (ObjectGuid const& g : _f.lucid)
            if (Player* p = ObjectAccessor::GetPlayer(*me, g))
                if (p->IsAlive() && p->HasAura(SPELL_LUCID) && !p->HasAura(SPELL_SLEEP))
                    lucid.push_back(p);
        for (auto it = _f.sleepers.begin(); it != _f.sleepers.end();)
        {
            Player* p = ObjectAccessor::GetPlayer(*me, it->player);
            bool drop = !p || !p->IsAlive() || !p->HasAura(SPELL_SLEEP);
            if (!drop)
                for (Player* l : lucid)
                    if (l->GetExactDist(p) <= Tune::kWakeRadiusYd)
                    {
                        p->RemoveAurasDueToSpell(SPELL_SLEEP);
                        p->CastSpell(p, SPELL_WAKE, true);
                        ++_f.woken;
                        drop = true;
                        break;
                    }
            if (drop)
            {
                if (it->stack)
                    Mechanic::Cancel(me, it->stack);
                it = _f.sleepers.erase(it);
            }
            else
                ++it;
        }
    }

    // The bots' guidance to a sleeper: a Stack on them for the current Lucid only (any older one goes first).
    void StackSleeper(Sleeper& s, Player* p)
    {
        if (s.stack)
            Mechanic::Cancel(me, s.stack);
        s.stack = {};
        MechanicRef stack = Mechanic::Stack(me, p, Tune::kWakeRadiusYd, Ms(SleeperStackMs(_f.heroic)));
        if (stack.IsValid())
        {
            stack.Eligible(Only(_f.lucid)).NoTelegraph().Tag(TAG_LUCID);
            s.stack = stack.Handle();
        }
    }

    void Sleep(uint32 now)
    {
        uint32 slept = 0;
        Creature* caster = Body(Champion::Hazzarah);
        if (!caster || (caster == me && _f.fallen))
            caster = me;
        for (Player* p : FightPlayers())
        {
            if (_f.lucid.count(p->GetGUID()) || p->HasAura(SPELL_SLEEP))
                continue;
            Aura* aura = caster->AddAura(SPELL_SLEEP, p);
            if (!aura)
                continue;
            if (_f.heroic)
            {
                aura->SetMaxDuration(-1);
                aura->SetDuration(-1);
            }
            Sleeper s;
            s.player = p->GetGUID();
            StackSleeper(s, p);
            _f.sleepers.push_back(s);
            ++slept;
        }
        _f.slept += slept;
        ++_f.sleeps;
        _f.wakeCheckAt = now;
        uint32 const risen = Illusions();
        LogCycle("sleep", Acore::StringFormat("n={} slept={} lucid={} illusions={}", _f.sleeps, slept,
            _f.lucid.size(), risen));
    }

    // EM7: 1 per 5 from the ring point nearest each sleeper picked (spread across the sleepers).
    uint32 Illusions()
    {
        if (_f.sleepers.empty())
            return 0;
        uint32 const count = PerK(Held(), Tune::kIllusionPerK);
        std::vector<ObjectGuid> order;
        for (Sleeper const& s : _f.sleepers)
            order.push_back(s.player);
        Acore::Containers::RandomResize(order, std::min<std::size_t>(order.size(), count));
        uint32 taken = 0;
        uint32 risen = 0;
        for (uint32 i = 0; i < count; ++i)
        {
            Player* p = ObjectAccessor::GetPlayer(*me, order[i % order.size()]);
            if (!p)
                continue;
            std::optional<std::size_t> const point = NearestRingPoint(p->GetPositionX(), p->GetPositionY(), taken);
            if (!point)
                break;
            taken |= 1u << *point;
            Position at = PosOf(kIllusionRing[*point]);
            at.SetOrientation(at.GetAngle(p));
            if (Creature* add = me->SummonCreature(NPC_ILLUSION, at, TEMPSUMMON_CORPSE_TIMED_DESPAWN, 5000))
            {
                _f.illusions.push_back(add->GetGUID());
                ++risen;
            }
        }
        _f.illusionsRisen += risen;
        return risen;
    }

    // Wake everyone and send the Illusions home (a form's end, the fight's end).
    void WakeAll(char const* why)
    {
        for (Sleeper const& s : _f.sleepers)
        {
            if (Player* p = ObjectAccessor::GetPlayer(*me, s.player))
                p->RemoveAurasDueToSpell(SPELL_SLEEP);
            if (s.stack)
                Mechanic::Cancel(me, s.stack);
        }
        for (ObjectGuid const& g : _f.lucid)
            if (Player* p = ObjectAccessor::GetPlayer(*me, g))
                p->RemoveAurasDueToSpell(SPELL_LUCID);
        for (ObjectGuid const& g : _f.illusions)
            if (Creature* add = me->GetMap()->GetCreature(g))
                add->DespawnOrUnsummon();
        if (!_f.sleepers.empty() || !_f.illusions.empty())
            Log("wake-all", Acore::StringFormat("why={} sleepers={} illusions={}", why, _f.sleepers.size(),
                _f.illusions.size()));
        _f.sleepers.clear();
        _f.lucid.clear();
        _f.illusions.clear();
        _f.sleepAt = kNever;
    }

    bool ChainBurn()
    {
        Creature* body = Body(Champion::Hazzarah);
        if (!body || body->HasUnitState(UNIT_STATE_CASTING) || (body == me && _f.fallen))
            return false;
        Unit* target = body->GetVictim();
        if (!target)
            target = PickOne();
        if (!target)
            return false;
        if (body->CastSpell(target, SPELL_CHAIN_BURN, false) != SPELL_CAST_OK)
            return false;
        Mechanic::NoteNextCastIn(body, SPELL_CHAIN_BURN, Ms(Tune::kChainBurnEveryMs));
        Log("chain-burn", Acore::StringFormat("bar by={}", body->GetName()));
        return true;
    }

    // ---- EM9 / EM10 / EM11 Renataki --------------------------------------------------------------------------------

    void UpdateRenataki(uint32 now)
    {
        if (Runs(Kit::Blades) && now >= _f.bladesAt)
        {
            Blades(now);
            _f.bladesAt = now + Tune::kBladesEveryMs;
            if (!_f.heroic && now + Tune::kBladesEveryMs + Tune::kBladesWarnMs > _f.formStart + Tune::kFormMs)
                _f.bladesAt = kNever;
        }
        if (Runs(Kit::Ambush) && now >= _f.ambushAt && _f.ambushLandAt == kNever)
        {
            Ambush(now);
            _f.ambushAt = now + Tune::kAmbushEveryMs;
            if (!_f.heroic && now + Tune::kAmbushEveryMs + Tune::kAmbushWarnMs > _f.formStart + Tune::kFormMs)
                _f.ambushAt = kNever;
        }
    }

    // EM9: from Renataki, or (heroic, he is dead) from every survivor in turn.
    Creature* BladesSource()
    {
        if (Creature* body = Body(Champion::Renataki))
            return body;
        for (uint32 i = 0; i < kChampions; ++i)
        {
            Champion const c = static_cast<Champion>((_f.bladesTurn + i) % kChampions);
            if (Alive(c))
                if (Creature* body = Body(c))
                {
                    _f.bladesTurn = (Index(c) + 1) % kChampions;
                    return body;
                }
        }
        return me;
    }

    bool Blades(uint32 now)
    {
        Creature* source = BladesSource();
        std::vector<Player*> const targets = Pick(FightPlayers(), PerK(Held(), Tune::kBladesPerK));
        if (targets.empty())
            return false;
        float const pct = BladesPct(_f.heroic) * Mult(Champion::Renataki);
        GuidSet set;
        Landing land;
        land.at = now + Tune::kBladesWarnMs;
        land.by = Champion::Renataki;
        for (Player* p : targets)
        {
            set.insert(p->GetGUID());
            land.targets.push_back(p->GetGUID());
        }
        MechanicRef ref = Mechanic::Spread(me, Tune::kBladesRadiusYd, Ms(Tune::kBladesWarnMs));
        if (ref.IsValid())
        {
            ref.Targets(set).Damage(pct).TankDamage(pct).School(kSchoolPhysical).Spell(SPELL_BLADES_HIT)
                .Within(Terrace()).Tag(TAG_BLADES);
            _f.tracked.push_back(ref.Handle());
        }
        _f.landings.push_back(land);
        ++_f.blades;
        LogCycle("blades", Acore::StringFormat("n={} by={} targets={} pct={:.0f}", _f.blades, source->GetName(),
            targets.size(), pct));
        _bladesSource = source->GetGUID();
        return true;
    }

    // EM10: he vanishes; the mark runs out; 3 s later he lands on them, then Gouge on his tank (EM11).
    bool Ambush(uint32 now)
    {
        Creature* body = Body(Champion::Renataki);
        if (!body || (body == me && _f.fallen))
            return false;
        Unit* tank = body->GetVictim();
        Player* mark = PickOne(tank ? tank->GetGUID() : ObjectGuid::Empty);
        if (!mark)
            return false;
        _f.ambushMark = mark->GetGUID();
        _f.ambushTank = tank ? tank->GetGUID() : ObjectGuid::Empty;
        _f.ambushLandAt = now + Tune::kAmbushWarnMs;
        body->CastSpell(body, SPELL_VANISH, true);
        body->AttackStop();
        body->SetReactState(REACT_PASSIVE);
        body->SetUnitFlag(UNIT_FLAG_NOT_SELECTABLE);
        body->SetVisible(false);
        float const pct = AmbushPct(_f.heroic) * Mult(Champion::Renataki);
        GuidSet const only{ mark->GetGUID() };
        MechanicRef ref = Mechanic::RunOut(me, mark, Tune::kAmbushRadiusYd, Ms(Tune::kAmbushWarnMs));
        if (ref.IsValid())
        {
            ref.Targets(only).Damage(pct).TankDamage(pct).School(kSchoolPhysical).Spell(SPELL_AMBUSH_HIT)
                .Within(Terrace()).Tag(TAG_AMBUSH);
            _f.tracked.push_back(ref.Handle());
        }
        ++_f.ambushes;
        LogCycle("ambush", Acore::StringFormat("n={} mark={} pct={:.0f}", _f.ambushes, mark->GetName(), pct));
        return true;
    }

    void UpdateAmbush(uint32 now)
    {
        if (_f.ambushLandAt == kNever || now < _f.ambushLandAt)
            return;
        _f.ambushLandAt = kNever;
        Creature* body = Body(Champion::Renataki);
        Player* mark = ObjectAccessor::GetPlayer(*me, _f.ambushMark);
        if (!body)
            return;
        if (mark && mark->IsAlive())
        {
            Position const at = mark->GetPosition();
            body->NearTeleportTo(at.GetPositionX(), at.GetPositionY(), at.GetPositionZ(), at.GetOrientation());
        }
        Unvanish(body);
        if (mark && mark->IsAlive())
            HitPct(body, mark, SPELL_AMBUSH_STRIKE, AmbushPct(_f.heroic), Champion::Renataki);
        // EM11: Gouge on the tank he had; the other tank takes him (H: the two tanks trade champions).
        if (Unit* tank = _f.ambushTank ? ObjectAccessor::GetUnit(*me, _f.ambushTank) : nullptr)
            if (tank->IsAlive())
            {
                body->CastSpell(tank, SPELL_GOUGE, true);
                Mechanic::TauntSwapNow(me, body, Ms(5000));
                if (_f.heroic)
                    if (Creature* other = Body(Champion::Hazzarah))
                        Mechanic::TauntSwapNow(me, other, Ms(5000));
                Log("gouge", Acore::StringFormat("on={}", tank->GetName()));
            }
    }

    void Unvanish(Creature* body)
    {
        if (!body)
            return;
        body->SetVisible(true);
        body->RemoveUnitFlag(UNIT_FLAG_NOT_SELECTABLE);
        if (!(body == me && _f.fallen) && !(body != me && body->GetEntry() == NPC_WUSHOOLAY_H))
            body->SetReactState(REACT_AGGRESSIVE);
    }

    // ---- EM12 / EM13 / EM14 Wushoolay ------------------------------------------------------------------------------

    void UpdateWushoolay(uint32 now)
    {
        if (Runs(Kit::Clouds) && now >= _f.cloudAt)
        {
            Clouds(now);
            _f.cloudAt = now + Tune::kCloudEveryMs;
            if (!_f.heroic && now + Tune::kCloudEveryMs >= _f.formStart + Tune::kFormMs)
                _f.cloudAt = kNever;
        }
        if (!Runs(Kit::Storm))
            return;
        if (now >= _f.forkedAt)
        {
            Forked();
            _f.forkedAt = now + Tune::kForkedEveryMs;
            if (!_f.heroic && now + Tune::kForkedEveryMs + Tune::kForkedWarnMs > _f.formStart + Tune::kFormMs)
                _f.forkedAt = kNever;
        }
        if (now >= _f.chainAt)
        {
            ChainLightning();
            _f.chainAt = now + Tune::kChainEveryMs;
            if (!_f.heroic && now + Tune::kChainEveryMs >= _f.formStart + Tune::kFormMs)
                _f.chainAt = kNever;
        }
    }

    bool Clouds(uint32 now)
    {
        std::vector<Player*> const targets = Pick(FightPlayers(), PerK(Held(), Tune::kCloudPerK));
        uint32 laid = 0;
        for (Player* p : targets)
        {
            Position const spot = p->GetPosition();
            if (!Mechanic::ZoneSetAdd(me, _f.cloudSet, spot, Tune::kCloudRadiusYd, Ms(Tune::kCloudWarnMs),
                Ms(Tune::kCloudLifeMs)))
                continue;
            CloudLook look;
            look.at = now + Tune::kCloudWarnMs;
            look.spot = spot;
            _f.cloudLooks.push_back(look);
            ++laid;
        }
        ++_f.clouds;
        LogCycle("cloud", Acore::StringFormat("n={} laid={} pct={:.0f}", _f.clouds, laid, CloudPct(_f.heroic)));
        return laid > 0;
    }

    // The cloud's look lands with it (a stalker under an effect 27 look at 8 yd, 30 s).
    void UpdateClouds(uint32 now)
    {
        for (auto it = _f.cloudLooks.begin(); it != _f.cloudLooks.end();)
        {
            if (now < it->at)
            {
                ++it;
                continue;
            }
            if (Creature* stalker = me->SummonCreature(NPC_CLOUD, it->spot, TEMPSUMMON_TIMED_DESPAWN,
                Tune::kCloudLifeMs + 1000))
                stalker->CastSpell(stalker, SPELL_CLOUD_LOOK, true);
            it = _f.cloudLooks.erase(it);
        }
    }

    bool Forked()
    {
        Creature* body = Body(Champion::Wushoolay);
        if (!body || body->HasUnitState(UNIT_STATE_CASTING) || (body == me && _f.fallen))
            return false;
        Player* target = PickOne();
        if (!target)
            return false;
        body->SetFacingToObject(target);
        body->CastSpell(target, SPELL_FORKED_BAR, false);
        float const pct = ForkedPct(_f.heroic) * Mult(Champion::Wushoolay);
        MechanicRef ref = Mechanic::Cone(me, body, Tune::kForkedAngleDeg, Tune::kForkedLengthYd,
            Ms(Tune::kForkedWarnMs));
        if (!ref.IsValid())
            return false;
        ref.Damage(pct).TankDamage(pct).School(kSchoolNature).Spell(SPELL_FORKED_HIT).Within(Terrace())
            .Tag(TAG_FORKED);
        _f.tracked.push_back(ref.Handle());
        ++_f.forked;
        LogCycle("forked", Acore::StringFormat("n={} at={} pct={:.0f}", _f.forked, target->GetName(), pct));
        return true;
    }

    void ChainLightning()
    {
        Creature* body = Body(Champion::Wushoolay);
        uint32 hit = 0;
        for (Player* p : FightPlayers())
        {
            HitPct(body, p, SPELL_CHAIN_HIT, ChainPct(_f.heroic), Champion::Wushoolay);
            ++hit;
        }
        ++_f.chains;
        LogCycle("chain", Acore::StringFormat("n={} hit={}", _f.chains, hit));
    }

    // ---- the landings (EM9: the blades on their own targets) ------------------------------------------------------

    void UpdateLandings(uint32 now)
    {
        for (auto it = _f.landings.begin(); it != _f.landings.end();)
        {
            if (now < it->at)
            {
                ++it;
                continue;
            }
            Creature* source = me->GetMap()->GetCreature(_bladesSource);
            for (ObjectGuid const& g : it->targets)
                if (Player* p = ObjectAccessor::GetPlayer(*me, g))
                    HitPct(source, p, SPELL_BLADES_STRIKE, BladesPct(_f.heroic), it->by);
            it = _f.landings.erase(it);
        }
    }

    // ---- heroic: deaths, Shared madness ----------------------------------------------------------------------------

    void Fall(Champion c, Creature* body, Unit* killer)
    {
        if (!_f.heroic || !Alive(c))
            return;
        _f.alive &= ~(1u << Index(c));
        ++_f.deaths;
        if (body == me)
        {
            // The frame's body lies down: it dies for real with the last one standing.
            _f.fallen = true;
            EndChase();
            me->InterruptNonMeleeSpells(false);
            me->AttackStop();
            me->StopMoving();
            me->GetMotionMaster()->Clear();
            me->SetReactState(REACT_PASSIVE);
            me->SetUnitFlag(UNIT_FLAG_NOT_SELECTABLE);
            me->SetUnitFlag2(UNIT_FLAG2_FEIGN_DEATH);
            me->SetDynamicFlag(UNIT_DYNFLAG_DEAD);
            me->SetStandState(UNIT_STAND_STATE_DEAD);
            Talk(TEXT_DEATH);
        }
        else if (body && body->IsAIEnabled)
            body->AI()->Talk(TEXT_DEATH);

        // The legacies (EM16): Gri'lek's Iron Blood and every survivor's Tremor; the rest run on by Runs(kit).
        uint32 const now = FightMs();
        uint32 const stacks = MadnessStacks(_f.alive);
        for (Champion s : { Champion::Grilek, Champion::Hazzarah, Champion::Renataki, Champion::Wushoolay })
        {
            if (!Alive(s))
                continue;
            Creature* survivor = Body(s);
            if (!survivor)
                continue;
            if (Aura* aura = survivor->GetAura(SPELL_MADNESS))
                aura->SetStackAmount(uint8(stacks));
            else if (Aura* added = survivor->AddAura(SPELL_MADNESS, survivor))
                added->SetStackAmount(uint8(stacks));
            if (c == Champion::Grilek)
            {
                survivor->AddAura(SPELL_IRON_BLOOD, survivor);
                if (_f.tremorAt[Index(s)] == kNever)
                    _f.tremorAt[Index(s)] = now + Tune::kTremorWarnMs + 1000 * uint32(Index(s));
            }
        }
        if (c == Champion::Grilek)
            _f.tremorAt[Index(Champion::Grilek)] = kNever;
        if (c == Champion::Renataki && _f.ambushLandAt != kNever)
            _f.ambushLandAt = kNever;
        RefreshDescriptor();
        RenewParks();
        LogCycle("death", Acore::StringFormat("champion={} alive={:#x} madness={} killer={}", KeyOf(c), _f.alive,
            stacks, killer ? killer->GetName() : "-"));

        // The last one has died: the frame's body dies for real (the kill, the loot, the credit).
        if (!_f.alive && _f.fallen)
        {
            StandUp();
            Unit* by = killer && killer->IsInWorld() ? killer : me;
            Unit::Kill(by, me);
        }
    }

    void StandUp()
    {
        if (!_f.fallen)
            return;
        _f.fallen = false;
        me->RemoveUnitFlag(UNIT_FLAG_NOT_SELECTABLE);
        me->RemoveUnitFlag2(UNIT_FLAG2_FEIGN_DEATH);
        me->RemoveDynamicFlag(UNIT_DYNFLAG_DEAD);
        me->SetStandState(UNIT_STAND_STATE_STAND);
    }

    // EM15: a champion within 15 yd of another deals 50% more damage (its aura on or off each second).
    void UpdateShared()
    {
        std::array<Creature*, kChampions> bodies{};
        for (Champion c : { Champion::Grilek, Champion::Hazzarah, Champion::Renataki, Champion::Wushoolay })
            if (Alive(c))
                bodies[Index(c)] = Body(c);
        for (std::size_t i = 0; i < kChampions; ++i)
        {
            Creature* a = bodies[i];
            if (!a)
                continue;
            bool near = false;
            for (std::size_t j = 0; j < kChampions && !near; ++j)
                if (j != i && bodies[j] && a->GetExactDist2d(bodies[j]) <= Tune::kSharedRadiusYd)
                    near = true;
            bool const has = a->HasAura(SPELL_SHARED_MADNESS);
            if (near && !has)
            {
                a->AddAura(SPELL_SHARED_MADNESS, a);
                Log("shared-madness", Acore::StringFormat("on={}", a->GetName()));
            }
            else if (!near && has)
                a->RemoveAurasDueToSpell(SPELL_SHARED_MADNESS);
        }
    }

    void HardEnrage()
    {
        _f.enraged = true;
        for (Champion c : { Champion::Grilek, Champion::Hazzarah, Champion::Renataki, Champion::Wushoolay })
            if (Creature* body = Body(c))
                if (!(body == me && _f.fallen))
                    body->CastSpell(body, SPELL_HARD_ENRAGE, true);
        Talk(TEXT_ENRAGE);
        LogCycle("enrage", "pct=300");
    }

    // ---- bots ------------------------------------------------------------------------------------------------------

    void RefreshDescriptor()
    {
        BossMechanics::Descriptor d;
        // EM3: the prey's Roots (until dispelled, or he arrives).
        d.dispels.push_back(BossMechanics::DispelEntry(SPELL_ROOTS, 3, true));
        // EM8: Chain Burn on the kick list.
        d.interrupts.emplace_back(0, SPELL_CHAIN_BURN, 2, Ms(Tune::kChainBurnEveryMs));
        // EM7: the Illusions before the champions.
        d.targets.emplace_back(uint32(NPC_ILLUSION), int8(2), BossMechanics::Who::Dps);
        if (_f.heroic)
        {
            // Two tanks, two tanked champions: the entries keep the tanks apart; Gouge's event swaps them (EM11).
            for (Champion c : { Champion::Hazzarah, Champion::Renataki })
                if (Creature* body = Body(c))
                    d.tauntSwaps.push_back(BossMechanics::TauntSwapEntry::ForUnit(body->GetGUID().GetRawValue(), 0, 0));
            if (_f.fallen)
                d.ignores.push_back(BossMechanics::IgnoreEntry::ForUnit(me->GetGUID().GetRawValue()));
            if (Creature* wush = Body(Champion::Wushoolay))
                d.targets.push_back(BossMechanics::TargetEntry::ForUnit(wush->GetGUID().GetRawValue(), int8(1),
                    BossMechanics::Who::Dps));
        }
        else if (_f.form == Champion::Renataki)
            d.tauntSwaps.push_back(BossMechanics::TauntSwapEntry::ForUnit(me->GetGUID().GetRawValue(), 0, 0));
        Mechanic::Describe(me, std::move(d));
    }

    // The tanks' spots (bots): normal, the body by the brazier in its tanked forms; heroic, Hazza'rah's and
    // Renataki's spots kept apart (EM15).
    void RenewParks()
    {
        for (MechanicHandle h : _f.parks)
            Mechanic::Cancel(me, h);
        _f.parks.clear();
        _f.parkAt = FightMs() + Tune::kParkRenewMs;
        if (!InFight())
            return;
        BossMechanics::Eligibility tankOnly;
        tankOnly.roles = BossMechanics::Role::Tank;
        auto park = [&](Point3 const& spot, Creature* body)
        {
            if (!body)
                return;
            MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(PosOf(spot)), kParkRadiusYd,
                Ms(Tune::kParkMs));
            if (!ref.IsValid())
                return;
            ref.Park(body).NoTelegraph().Eligible(tankOnly).Within(Terrace()).Tag(TAG_PARK);
            _f.parks.push_back(ref.Handle());
        };
        if (_f.heroic)
        {
            park(kHazzarahSpot, Body(Champion::Hazzarah));
            park(kRenatakiSpot, Body(Champion::Renataki));
        }
        else if (_f.form != Champion::Grilek)
            park(kNormalTankSpot, me);
    }

    DungeonKit::ArenaGuard _arena;
    FightState _f;
    std::array<ObjectGuid, kChampions> _bodies{};
    ObjectGuid _bladesSource;
    uint32 _idleMs = 0;
};

// ---- the heroic champions' own bodies (301473-301475) ---------------------------------------------------------------

struct npc_zg_edge_champion : public ScriptedAI
{
    explicit npc_zg_edge_champion(Creature* creature) : ScriptedAI(creature) { }

    boss_edge_of_madness_rework* Frame() const
    {
        return boss_edge_of_madness_rework::InInstanceOf(me);
    }

    void Reset() override
    {
        if (me->GetEntry() == NPC_WUSHOOLAY_H)
            me->SetReactState(REACT_PASSIVE);
    }

    // Wushoolay stands at the brazier and casts (SPEC "Heroic": no threat list): she never walks after anyone.
    void AttackStart(Unit* who) override
    {
        if (me->GetEntry() == NPC_WUSHOOLAY_H)
            return;
        ScriptedAI::AttackStart(who);
    }

    void JustEngagedWith(Unit* who) override
    {
        if (boss_edge_of_madness_rework* frame = Frame())
            frame->BodyEngaged(who);
    }

    void EnterEvadeMode(EvadeReason why) override
    {
        // The frame owns the fight: while it runs, a body never walks home on its own (it is pulled back in).
        if (boss_edge_of_madness_rework* frame = Frame())
            if (frame->InFight())
            {
                DoZoneInCombat();
                return;
            }
        ScriptedAI::EnterEvadeMode(why);
    }

    void JustDied(Unit* killer) override
    {
        if (boss_edge_of_madness_rework* frame = Frame())
            frame->ChampionDied(me, killer);
    }

    void OnSpellFailed(SpellInfo const* spell) override
    {
        if (spell && spell->Id == SPELL_CHAIN_BURN)
            if (boss_edge_of_madness_rework* frame = Frame())
                frame->ChainBurnKicked();
    }

    void UpdateAI(uint32 /*diff*/) override
    {
        if (!UpdateVictim())
            return;
        boss_edge_of_madness_rework* frame = Frame();
        if (frame && frame->HoldsBody(me))
            return;
        if (me->HasUnitState(UNIT_STATE_CASTING))
            return;
        DoMeleeAttackIfReady();
    }
};

// ---- EM7 the Nightmare Illusions (301476) ---------------------------------------------------------------------------

struct npc_zg_edge_illusion : public ScriptedAI
{
    explicit npc_zg_edge_illusion(Creature* creature) : ScriptedAI(creature) { }

    void Reset() override
    {
        me->SetReactState(REACT_PASSIVE);
    }

    // It walks at a sleeper and never swings (the zone-in must not turn it on a player).
    void AttackStart(Unit* /*who*/) override { }

    void IsSummonedBy(WorldObject* /*summoner*/) override
    {
        me->SetDisplayId(kIllusionDisplays[urand(0, kIllusionDisplays.size() - 1)]);
        me->SetReactState(REACT_PASSIVE);
        DungeonKit::SetRunSpeedPct(me, Tune::kIllusionRunPct);
        me->CastSpell(me, SPELL_ILLUSION_RISE, true);
    }

    void UpdateAI(uint32 diff) override
    {
        if (_fadeMs)
        {
            if (_fadeMs <= diff)
                me->DespawnOrUnsummon();
            else
                _fadeMs -= diff;
            return;
        }
        _checkMs += diff;
        if (_checkMs < Tune::kWakeCheckMs)
            return;
        _checkMs = 0;
        boss_edge_of_madness_rework* frame = boss_edge_of_madness_rework::InInstanceOf(me);
        Player* sleeper = frame ? frame->NearestSleeper(me) : nullptr;
        if (!sleeper)
        {
            // Nobody left asleep: it fades.
            me->GetMotionMaster()->Clear();
            _fadeMs = Tune::kIllusionFadeMs;
            return;
        }
        if (me->GetExactDist2d(sleeper) <= Tune::kIllusionReachYd)
        {
            frame->IllusionReached(me, sleeper);
            me->GetMotionMaster()->Clear();
            _fadeMs = 1;
            return;
        }
        bool const following = me->GetMotionMaster()->GetCurrentMovementGeneratorType() == FOLLOW_MOTION_TYPE;
        if (sleeper->GetGUID() != _target || !following)
        {
            _target = sleeper->GetGUID();
            me->GetMotionMaster()->Clear();
            me->GetMotionMaster()->MoveFollow(sleeper, 0.5f, 0.f);
        }
    }

private:
    ObjectGuid _target;
    uint32 _checkMs = 0;
    uint32 _fadeMs = 0;
};

// ---- the brazier (GO 180327, Df-16, Df-36) --------------------------------------------------------------------------

struct go_zg_edge_brazier : public GameObjectAI
{
    explicit go_zg_edge_brazier(GameObject* go) : GameObjectAI(go) { }

    bool GossipHello(Player* player, bool reportUse) override
    {
        if (reportUse)
            return true;
        InstanceScript* instance = ZulGurubKit::ZgInstance(me);
        if (!instance)
            return false;
        SummonVerdict const verdict = ZulGurubKit::SummonEncounter(instance, kSummonEdge);
        LogMechanicLine(player, verdict);
        if (verdict == SUMMON_DONE_NOW)
            if (boss_edge_of_madness_rework* frame = boss_edge_of_madness_rework::InInstanceOf(me))
                frame->BrazierLit();
        return false;
    }

private:
    static void LogMechanicLine(Player* player, SummonVerdict verdict)
    {
        DungeonKit::LogMechanic(kLogDungeon, kKey, "brazier", Acore::StringFormat("by={} verdict={}",
            player ? player->GetName() : "-", uint32(verdict)));
    }
};

// ---- EM8 Chain Burn: the bar finished ------------------------------------------------------------------------------

class spell_zg_edge_chain_burn : public SpellScript
{
    PrepareSpellScript(spell_zg_edge_chain_burn);

    void AfterCastDone()
    {
        Unit* caster = GetCaster();
        if (boss_edge_of_madness_rework* frame = boss_edge_of_madness_rework::InInstanceOf(caster))
            frame->ChainBurnLanded(caster);
    }

    void Register() override
    {
        AfterCast += SpellCastFn(spell_zg_edge_chain_burn::AfterCastDone);
    }
};

// ---- `.dbtest zg edge <subcommand>` ---------------------------------------------------------------------------------

namespace
{
    boss_edge_of_madness_rework* FindAI(ChatHandler* handler)
    {
        Player* player = handler->GetPlayer();
        boss_edge_of_madness_rework* ai = player ? boss_edge_of_madness_rework::InInstanceOf(player) : nullptr;
        if (!ai)
            handler->SendSysMessage("edge: no Edge of Madness body in this instance (`.dbtest zg summon edge`)");
        return ai;
    }

    bool FireMech(ChatHandler* handler, bool (boss_edge_of_madness_rework::*fire)(), char const* what)
    {
        boss_edge_of_madness_rework* ai = FindAI(handler);
        if (!ai)
            return true;
        bool const ok = (ai->*fire)();
        handler->PSendSysMessage("edge {}: {}", what, ok ? "fired" : "refused (not fighting, or nothing to act on)");
        return true;
    }

    bool HandleInfo(ChatHandler* handler)
    {
        return ZgTest::ShowBossInfo(handler, ZgEdge::kEntry, ZgEdge::kSlot);
    }

    bool HandleState(ChatHandler* handler)
    {
        if (boss_edge_of_madness_rework* ai = FindAI(handler))
            ai->PrintState(handler);
        return true;
    }

    bool HandleForm(ChatHandler* handler, uint32 index)
    {
        boss_edge_of_madness_rework* ai = FindAI(handler);
        if (!ai)
            return true;
        handler->PSendSysMessage("edge form {}: {}", index, ai->TestForm(index) ? "taken" :
            "refused (normal fights only; 0 Gri'lek, 1 Hazza'rah, 2 Renataki, 3 Wushoolay)");
        return true;
    }

    bool HandleChase(ChatHandler* h) { return FireMech(h, &boss_edge_of_madness_rework::TestChase, "chase"); }
    bool HandleTremor(ChatHandler* h) { return FireMech(h, &boss_edge_of_madness_rework::TestTremor, "tremor"); }
    bool HandleSleep(ChatHandler* h) { return FireMech(h, &boss_edge_of_madness_rework::TestSleep, "sleep"); }
    bool HandleBlades(ChatHandler* h) { return FireMech(h, &boss_edge_of_madness_rework::TestBlades, "blades"); }
    bool HandleAmbush(ChatHandler* h) { return FireMech(h, &boss_edge_of_madness_rework::TestAmbush, "ambush"); }
    bool HandleCloud(ChatHandler* h) { return FireMech(h, &boss_edge_of_madness_rework::TestCloud, "cloud"); }
    bool HandleCone(ChatHandler* h) { return FireMech(h, &boss_edge_of_madness_rework::TestCone, "cone"); }
    bool HandleChain(ChatHandler* h) { return FireMech(h, &boss_edge_of_madness_rework::TestChain, "chain"); }
    bool HandleBurn(ChatHandler* h) { return FireMech(h, &boss_edge_of_madness_rework::TestBurn, "burn"); }
    bool HandleEnrage(ChatHandler* h) { return FireMech(h, &boss_edge_of_madness_rework::TestEnrage, "enrage"); }

    ChatCommandTable const& EdgeOfMadnessTestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info",   HandleInfo,   SEC_GAMEMASTER, Console::No },
            { "state",  HandleState,  SEC_GAMEMASTER, Console::No },
            { "form",   HandleForm,   SEC_GAMEMASTER, Console::No },
            { "chase",  HandleChase,  SEC_GAMEMASTER, Console::No },
            { "tremor", HandleTremor, SEC_GAMEMASTER, Console::No },
            { "sleep",  HandleSleep,  SEC_GAMEMASTER, Console::No },
            { "blades", HandleBlades, SEC_GAMEMASTER, Console::No },
            { "ambush", HandleAmbush, SEC_GAMEMASTER, Console::No },
            { "cloud",  HandleCloud,  SEC_GAMEMASTER, Console::No },
            { "cone",   HandleCone,   SEC_GAMEMASTER, Console::No },
            { "chain",  HandleChain,  SEC_GAMEMASTER, Console::No },
            { "burn",   HandleBurn,   SEC_GAMEMASTER, Console::No },
            { "enrage", HandleEnrage, SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_edge_of_madness_rework()
{
    if (kWave2Bound)
        RegisterDungeonReworkCreatureAI(boss_edge_of_madness_rework, ZulGurubRework::kInstanceScriptName);
    // The new entries and the brazier are this build's own rows: bound whatever the wave (the brazier summons through
    // the instance's one path, which stands the stock Gri'lek until wave 2 binds; the champions and the Illusions are
    // only summoned by the reworked body).
    RegisterDungeonReworkCreatureAI(npc_zg_edge_champion, ZulGurubRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_zg_edge_illusion, ZulGurubRework::kInstanceScriptName);
    RegisterDungeonReworkGameObjectAI(go_zg_edge_brazier, ZulGurubRework::kInstanceScriptName);
    RegisterSpellScript(spell_zg_edge_chain_burn);
    ZgTest::RegisterBoss(ZgEdge::kKey, EdgeOfMadnessTestCommands());
}
