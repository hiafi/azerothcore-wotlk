/*
 * mod-dungeon-bosses, Zul'Gurub D10H: Hakkar's hard mode, Aspects (heroic only; SPEC docs/dungeons/zul-gurub-rework.md
 * "## Hakkar", "### Hard mode", HK9-HK18, rulings 9, 12, 13, 139-143; HANDOFF section 3.7.10, rules 32 and 33, section
 * 7 #4 A, #7 A, #22 A, Df-21 to Df-23). It fights on D10's AI (boss_hakkar_rework) through HakkarFight.h and never
 * edits it. Every number is HakkarHardModeLogic.h's.
 *
 *   The trigger      S0's: a heroic pull with at least one aspect in force (the priests' hard mode kills, or the GM
 *                    override `.dbtest zg aspects` / `hardmode hakkar on`), latched by the instance at the pull.
 *                    D10 asks the factory registered here for one per hard mode pull: the whole heroic (three Sons a
 *                    cycle) at 1,055,000 a player at every aspect count, the Sons 5,500 a player, and the aspects read
 *                    once (the mask in force at the pull). One INFO line on arming.
 *   The frame        each unbound loa gives a mark from the pull and a course from the drink that drinks it (the fixed
 *                    order Hir'eek, Hethiss, Shadra, Shirvallah, Bethekk, skipping the bound): "<Loa> is mine!".
 *   HK9  Shriek      (Hir'eek's mark) at 5 s every cycle a 2 s bar; casting when it ends: silenced 6 s. Bots: Quiet
 *   HK10 Dives       (course) at 15 and 35 s two lanes 8 yd wide from him through two players (named 4 s
 *                    before, BM-Z3's lane aims; the bots stand on the aims), 90% and a 2 s knockdown; he charges the
 *                    first, Hir'eek's shade flies the second; each lane burns 15 s (20% a second) and boils away every
 *                    pool it crosses: Noxious Fumes, a stack on every player per pool (three for a black one)
 *   HK11 Venom       (Hethiss's mark) every 3 s in a pool a stack, 1% every 3 s each; the drink takes them all
 *                    off. Bots: the soak window opens 5 s before the drink (as late as it can be)
 *   HK12 Serpent     (course) a poisoned pool with anyone in it while he drinks grows 2 yd for good. Bots: out 1.5 s
 *                    early
 *   HK13 the Brood   (Shadra's mark) with each wave of Sons, 1 Spawn of Shadra per 5 latches onto a random player,
 *                    20% a second until it dies
 *   HK14 Wrapped     (course) at 30 s 1 per 5 are wrapped (a cocoon, Vehicle 531) and dragged by a spider toward
 *                    the nearest drop: cut free when the cocoon dies; the drag stops when the spider dies, and it
 *                    leaves a 4 yd pool; over the edge is a scripted death (section 7 #22 A)
 *   HK15 Lacerate    (Shirvallah's mark) his melee leaves a stack on his tank, 2% every 3 s each, the whole fight
 *   HK16 the Oath    (course) a wave's three Sons die within 10 s of each other or rise at full health. Bots:
 *                    BM-Z1's kill together
 *   HK17 the Hunt    (Bethekk's mark) one Mark, passed every 30 s; 1 prowler per 10 comes for the Marks every 20
 *                    s; a dead prowler bursts 2 s later, 6 yd, 50%
 *   HK18 the Gaze    (course) three Marks, hidden only inside a pool (the ledger's holders); the Gaze rises 1 a
 *                    second a Mark in the open and falls 1 a second while every Mark is hidden; at 100 a Mark dies and
 *                    he gains 25% damage done for the rest of the fight
 *   The ladder       at the kill: Hakkar's ladder in a chest (KT-R LootChest; section 7 #7 A), DATA_HAKKAR_LADDER,
 *                    and at five aspects Godslayer to every player on the map, bots included (Df-21)
 *
 * `.dbtest zg hakkarhm <subcommand>` fires one mechanic now (the table at the end). Every firing logs one INFO line
 * "zg hakkar hm-<mechanic> ..." with his health percent (rule 40).
 *
 * Mirrored code (AGENTS.md credit rule): the Oath's lie-down and stand-up follow this build's Thekal (D4,
 * boss_thekal_rework.cpp), the cocoon's carry the build's Mar'li (D3, npc_marli_cocoon_rework), the Gaze meter the
 * build's Bethekk (D5H): this repository's own code. Nothing from another core.
 */

#include "BossMechanics.h"
#include "Chat.h"
#include "ChatCommand.h"
#include "Containers.h"
#include "Creature.h"
#include "CreatureAI.h"
#include "CreatureScript.h"
#include "DungeonKit.h"
#include "DungeonKitLoot.h"
#include "DungeonKitRaid.h"
#include "DungeonKitRaidUnits.h"
#include "HakkarFight.h"
#include "HakkarHardModeLogic.h"
#include "HakkarLogic.h"
#include "InstanceScript.h"
#include "Map.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "PassiveAI.h"
#include "Player.h"
#include "Random.h"
#include "ScriptedCreature.h"
#include "SpellAuras.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include "ZulGurubKit.h"
#include "ZulGurubRework.h"
#include "ZulGurubTestCommand.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

using namespace Acore::ChatCommands;
using namespace ZulGurubRework;
using namespace ZgHakkarHardMode;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;
using ZgHakkar::HakkarFight;
using ZgHakkar::HakkarHardMode;

static_assert(Tune::kHealthPerPlayer >= ZgHakkar::Tune::kHeroicHealthPerPlayer, "hard mode at least heroic");
static_assert(kSpellSlice.first + kSpellCount - 1 <= kSpellSlice.last, "the spells fit the slice");
static_assert(NPC_HIREEK_SHADE <= kCreatureRange.last, "the creatures fit the range");

namespace
{
    uint32 constexpr kNever = std::numeric_limits<uint32>::max();
    // The Shriek's bar skips the GCD (nothing of his is kickable; Jeklik's JK2 flags).
    TriggerCastFlags constexpr kBarCastFlags = TRIGGERED_IGNORE_GCD;
    uint32 constexpr kPointDive = 1;
    uint32 constexpr kPointShade = 2;

    Milliseconds Ms(uint32 ms)
    {
        return Milliseconds(ms);
    }

    char const* LoaName(uint32 loa)
    {
        return loa < kLoaCount ? kPriests[loa].loaName : "-";
    }

    std::string MaskNames(uint32 mask)
    {
        std::string out;
        for (uint32 loa = 0; loa < kLoaCount; ++loa)
            if (HasLoa(mask, loa))
            {
                if (!out.empty())
                    out += ",";
                out += LoaName(loa);
            }
        return out.empty() ? std::string("-") : out;
    }

    // Every player aura of the aspects (stripped map-wide at the end, rule 4; the frame strips D10's).
    std::vector<uint32> const& PlayerAuras()
    {
        static std::vector<uint32> const auras{ SPELL_DEAFENED, SPELL_DIVE_KNOCKDOWN, SPELL_NOXIOUS_FUMES, SPELL_VENOM,
            SPELL_LACERATE, SPELL_MARK_HUNT, SPELL_MARK_GAZE };
        return auras;
    }

    // What an add's AI hands the hard mode: acted on in the next update (RB-19: an add can die inside a registry pass).
    enum class AddEvent : uint8
    {
        CocoonOpened,       // HK14 the cocoon died: the player is free
        CocoonArrived,      // HK14 the drag reached the edge
        DraggerDied,        // HK14 the spider died: its pool, the drag stops
        ProwlerDied,        // HK17 the burst
    };

    struct Pending
    {
        AddEvent what;
        ObjectGuid unit;
        Position at;
    };

    struct DiveLane
    {
        float bearing = 0.f;
        BossMechanics::Geo::Vec3 aim;
        ObjectGuid target;
    };

    struct Dive
    {
        uint32 index = 0;
        Position origin;
        std::vector<DiveLane> lanes;
        uint32 lineAt = 0;
        uint32 strikeAt = 0;
        uint32 returnAt = kNever;
        bool lined = false;
        bool struck = false;
    };

    struct Wrap
    {
        ObjectGuid player;
        ObjectGuid cocoon;
        ObjectGuid dragger;
        uint32 dragAt = 0;
        bool dragging = false;
    };

    struct Latch
    {
        ObjectGuid unit;
        ObjectGuid target;
        bool latched = false;
    };

    struct Prowler
    {
        ObjectGuid unit;
        ObjectGuid target;
        uint32 biteAt = 0;
    };
}

class hakkar_aspects;

// The fighting Hakkar's hard mode of `obj`'s instance (nullptr: none in progress).
static hakkar_aspects* LiveAspects(WorldObject const* obj);

// ---- the cocoon (npc_zg_hakkar_cocoon, HK14): Mar'li's carry on Vehicle 531 -----------------------------------------

struct npc_zg_hakkar_cocoon : public NullCreatureAI
{
    explicit npc_zg_hakkar_cocoon(Creature* creature) : NullCreatureAI(creature) { }

    bool Seat(Player* player)
    {
        return _carry.Seat(me, player, ZgMarli::kCocoonSeat);
    }

    void Drag(Position const& edge)
    {
        _carry.Start(me, { edge }, false);
    }

    // An empty path: CarryVehicle sends no more legs (no stall resend) and the passenger stays (Mar'li's pause).
    void Pause()
    {
        _carry.Start(me, {}, false);
        me->GetMotionMaster()->Clear(false);
        me->StopMoving();
    }

    void Release()
    {
        _carry.Release(me);
    }

    ObjectGuid Passenger() const
    {
        return _carry.Passenger();
    }

    void MovementInform(uint32 type, uint32 id) override;
    void UpdateAI(uint32 diff) override;
    void JustDied(Unit* killer) override;

private:
    DungeonKit::CarryVehicle _carry;
};

// ---- the brood, the spider, the prowler and the shade (npc_zg_hakkar_hm_add) ----------------------------------------
// Passive: the hard mode moves them and casts their bites; they never swing or pick a target of their own. A death is
// handed to the hard mode (its pool, its burst).

struct npc_zg_hakkar_hm_add : public ScriptedAI
{
    explicit npc_zg_hakkar_hm_add(Creature* creature) : ScriptedAI(creature) { }

    void Reset() override
    {
        me->SetReactState(REACT_PASSIVE);
    }

    void AttackStart(Unit* /*who*/) override { }
    void UpdateAI(uint32 /*diff*/) override { }

    void EnterEvadeMode(EvadeReason why) override
    {
        if (!LiveAspects(me))
            ScriptedAI::EnterEvadeMode(why);
    }

    void JustDied(Unit* killer) override;
};

// ---- the hard mode --------------------------------------------------------------------------------------------------

class hakkar_aspects : public HakkarHardMode
{
public:
    explicit hakkar_aspects(Creature* boss)
    {
        InstanceScript* instance = boss ? ZulGurubKit::ZgInstance(boss) : nullptr;
        _mask = instance ? ZulGurubKit::AspectMask(instance) : 0;
        _count = AspectCount(_mask);
        _beats = HmCycleBeats();
    }

    // ---- HakkarHardMode -------------------------------------------------------------------------------------------

    void ConfigurePools(HakkarFight& /*fight*/, BossMechanics::Pools::Spec& spec) override
    {
        // HK18: the Marks of the Gaze hold a poisoned pool (the ledger's holders); the Hunt's single Mark does not.
        if (HasLoa(_mask, LOA_BETHEKK))
            spec.HolderAura(SPELL_MARK_GAZE);
    }

    void ConfigureDrink(HakkarFight& /*fight*/, uint32 n, BossMechanics::Pools::DrinkSpec& s) override
    {
        DrinkRule const r = DrinkRuleFor(_mask, _forced, n);
        s.Lead(Ms(r.leadMs));
        if (r.outByMs)
            s.OutBy(Ms(r.outByMs));
        if (r.holdersStay)
            s.HoldersStay();
    }

    uint32 SonHealthPerPlayer(HakkarFight const& /*fight*/) const override
    {
        return Tune::kSonHealthPerPlayer;
    }

    bool JoinsFight(Creature const* summon) const override
    {
        switch (summon ? summon->GetEntry() : 0)
        {
            case NPC_SPAWN_OF_SHADRA:
            case NPC_COCOON:
            case NPC_DRAGGER:
            case NPC_PROWLER:
                return true;
            default:
                return false;
        }
    }

    void ConfigureDescriptor(HakkarFight& /*fight*/, BossMechanics::Descriptor& d) override
    {
        // Kill order (SPEC Boss data): the cocoons, the spiders that drag them, the brood, the prowlers, then D10's
        // Sons (priority 1).
        if (HasLoa(_mask, LOA_SHADRA))
        {
            d.targets.emplace_back(uint32(NPC_COCOON), int8(6), BossMechanics::Who::Dps);
            d.targets.emplace_back(uint32(NPC_DRAGGER), int8(5), BossMechanics::Who::Dps);
            d.targets.emplace_back(uint32(NPC_SPAWN_OF_SHADRA), int8(4), BossMechanics::Who::Dps);
        }
        if (HasLoa(_mask, LOA_BETHEKK))
            d.targets.emplace_back(uint32(NPC_PROWLER), int8(3), BossMechanics::Who::Dps);
    }

    void OnEngage(HakkarFight& fight) override
    {
        uint32 const now = fight.FightMs();
        _passAt = HasLoa(_mask, LOA_BETHEKK) ? Tune::kMarkFirstMs : kNever;
        _prowlerAt = HasLoa(_mask, LOA_BETHEKK) ? Tune::kProwlerFirstMs : kNever;
        _markSpell = SPELL_MARK_HUNT;
        _markCount = Tune::kHuntMarks;
        std::string order;
        for (uint32 n = 1; n <= _count; ++n)
        {
            if (!order.empty())
                order += ">";
            order += LoaName(LoaAtDrink(_mask, n));
        }
        fight.Log("hm-armed", Acore::StringFormat("aspects={} mask={} ({}) order={} health_pp={} son_pp={} held={} "
            "brood={} wrap={} prowlers={} at={}s", _count, _mask, MaskNames(_mask), order.empty() ? "-" : order,
            Tune::kHealthPerPlayer, Tune::kSonHealthPerPlayer, fight.Held(), fight.Targets(Tune::kBroodPerK),
            fight.Targets(Tune::kWrapPerK), fight.Targets(Tune::kProwlerPerK), now / 1000));
    }

    void OnUpdate(HakkarFight& fight, uint32 /*diff*/) override
    {
        uint32 const now = fight.FightMs();
        DrainPending(fight);
        UpdateBeats(fight, now);
        if (_shriekEndAt != kNever && now >= _shriekEndAt)
            ResolveShriek(fight);
        UpdateDives(fight, now);
    }

    void OnBeat(HakkarFight& fight) override
    {
        uint32 const now = fight.FightMs();
        DrainPending(fight);
        VenomBeat(fight);
        SerpentBeat(fight);
        OathBeat(fight, now);
        BroodBeat(fight);
        WrapBeat(fight, now);
        HuntBeat(fight, now);
        GazeBeat(fight);
        LacerateClean(now);
    }

    void OnDrinkStart(HakkarFight& fight, uint32 n) override
    {
        // HK11: only the drink takes Venom off.
        uint32 cleared = 0;
        if (HasLoa(_mask, LOA_HETHISS))
        {
            for (auto const& ref : fight.Hakkar()->GetMap()->GetPlayers())
                if (Player* p = ref.GetSource())
                    if (p->HasAura(SPELL_VENOM))
                    {
                        p->RemoveAurasDueToSpell(SPELL_VENOM);
                        ++cleared;
                    }
            _venom.clear();
        }
        _grownThisDrink.clear();
        uint32 const loa = LoaAtDrink(_mask, n);
        if (loa < kLoaCount)
        {
            _drunk |= 1u << loa;
            fight.Say(LoaText(loa));
            if (loa == LOA_BETHEKK)
                StartGaze(fight, "drink");
        }
        fight.LogCycle("hm-drink", Acore::StringFormat("n={} loa={} courses={} venom_cleared={}", n, LoaName(loa),
            MaskNames(Courses(fight)), cleared));
    }

    void OnSonsSummoned(HakkarFight& fight, std::vector<Creature*> const& sons, uint32 wave) override
    {
        if (HasLoa(_mask, LOA_SHADRA))
            SummonBrood(fight, sons, "wave");
        if (CourseInCycle(_mask, _forced, LOA_SHIRVALLAH, ZgHakkar::CycleOf(fight.FightMs())))
            SwearOath(fight, sons, wave);
    }

    void OnSonDamageTaken(HakkarFight& fight, Creature* son, Unit* /*attacker*/, uint32& damage) override
    {
        OathMember* m = OathOf(son);
        if (!m)
            return;
        if (m->fallen)
        {
            damage = 0;
            return;
        }
        if (damage < son->GetHealth())
            return;
        damage = son->GetHealth() > 1 ? son->GetHealth() - 1 : 0;
        m->fallen = true;
        m->fallenAt = fight.FightMs();
        LayDown(son);
        fight.LogCycle("hm-oath", Acore::StringFormat("fallen wave={} son={} down={}", m->wave,
            son->GetGUID().GetCounter(), FallenIn(m->wave)));
    }

    void OnSonDied(HakkarFight& /*fight*/, Creature* son, uint32 /*pool*/) override
    {
        if (!son)
            return;
        uint64 const raw = son->GetGUID().GetRawValue();
        std::erase_if(_oath, [raw](OathMember const& m) { return m.son == raw; });
    }

    void OnMeleeHit(HakkarFight& fight, Unit* victim, uint32 /*damage*/) override
    {
        if (!HasLoa(_mask, LOA_SHIRVALLAH) || !victim || !victim->IsPlayer() || !victim->IsAlive())
            return;
        uint32 const now = fight.FightMs();
        uint64 const raw = victim->GetGUID().GetRawValue();
        auto it = _lacerateAt.find(raw);
        if (it != _lacerateAt.end() && now < it->second)
            return;
        _lacerateAt[raw] = now + Tune::kLacerateEveryMs;
        uint32 const stacks = DungeonKit::AddStacks(victim, SPELL_LACERATE, 1, fight.Hakkar(),
            Tune::kLacerateMaxStacks);
        ++_lacerates;
        if (stacks % 5 == 0)
            fight.LogCycle("hm-lacerate", Acore::StringFormat("tank={} stacks={}", victim->GetName(), stacks));
    }

    void OnKill(HakkarFight& fight) override
    {
        Creature* boss = fight.Hakkar();
        Ladder const l = LadderFor(_count, fight.Held());
        std::vector<DungeonKit::LootDraw> draws;
        if (l.grabBags)
        {
            draws.push_back({ 0, { kItemFieryCore }, l.grabBags, DungeonKit::Draw::Repeat, "grab-core" });
            draws.push_back({ 0, { kItemIllusionDust }, l.grabBags, DungeonKit::Draw::Repeat, "grab-dust" });
            draws.push_back({ 0, std::vector<uint32>(kGrabBagGems.begin(), kGrabBagGems.end()), l.grabBags,
                DungeonKit::Draw::Repeat, "grab-gem" });
        }
        if (l.heroicItems)
            draws.push_back({ kLadderHeroicListRef, {}, l.heroicItems, DungeonKit::Draw::Distinct, "heroic" });
        if (l.hardModeItems)
            draws.push_back({ kLadderHardModeListRef, {}, l.hardModeItems, DungeonKit::Draw::Distinct, "hm" });
        if (l.mounts)
            draws.push_back({ 0, std::vector<uint32>(kLadderMounts.begin(), kLadderMounts.end()), l.mounts,
                DungeonKit::Draw::Repeat, "mounts" });
        DungeonKit::RaidLoot loot;
        if (!draws.empty())
            loot = fight.Frame().LootChest(GO_LADDER_CHEST, draws);
        if (InstanceScript* instance = ZulGurubKit::ZgInstance(boss))
            instance->SetData(DATA_HAKKAR_LADDER, l.aspects);
        uint32 const titled = l.title ? ZulGurubKit::GrantGodslayer(boss->GetMap()) : 0;
        fight.Log("hm-ladder", Acore::StringFormat("aspects={} held={} per10={} grab={} heroic={} hm={} mounts={} "
            "rows={} asked={} added={} chests={} title={} titled={}", l.aspects, fight.Held(), l.perTen, l.grabBags,
            l.heroicItems, l.hardModeItems, l.mounts, LadderRows(l), loot.asked, loot.added, loot.chests,
            l.title ? 1 : 0, titled));
    }

    void OnEnd(HakkarFight& fight, bool died) override
    {
        Creature* boss = fight.Hakkar();
        for (Wrap const& w : _wraps)
            if (Creature* cocoon = boss->GetMap()->GetCreature(w.cocoon))
                if (npc_zg_hakkar_cocoon* ai = CocoonAI(cocoon))
                    ai->Release();
        for (OathMember const& m : _oath)
            if (Creature* son = boss->GetMap()->GetCreature(ObjectGuid(m.son)))
                if (son->IsAlive())
                    son->SetStandState(UNIT_STAND_STATE_STAND);
        if (_meter.Active())
            _meter.End(boss);
        boss->RemoveAurasDueToSpell(SPELL_FED);
        boss->RemoveAurasDueToSpell(SPELL_GAZE_MIRROR);
        if (_diving)
        {
            boss->GetMotionMaster()->Clear();
            _diving = false;
        }
        uint32 stripped = 0;
        for (auto const& ref : boss->GetMap()->GetPlayers())
            if (Player* p = ref.GetSource())
                for (uint32 spell : PlayerAuras())
                    if (p->HasAura(spell))
                    {
                        p->RemoveAurasDueToSpell(spell);
                        ++stripped;
                    }
        fight.Log("hm-end", Acore::StringFormat("died={} aspects={} drunk={} shrieks={} deafened={} dives={} boiled={} "
            "fumes={} venom={} grown={} brood={} wraps={} cut={} over_edge={} spider_pools={} lacerates={} oaths={} "
            "kept={} risen={} marks={} prowlers={} bursts={} feasts={} gaze={} stripped={}", died ? 1 : 0, _count,
            MaskNames(_drunk), _shrieks, _deafened, _divesStruck, _boiled, _fumesGiven, _venomGiven, _grown, _broodUp,
            _wrapsMade, _cutFree, _overEdge, _spiderPools, _lacerates, _oathsSworn, _oathsKept, _risen, _marksGiven,
            _prowlersUp, _bursts, _feasts, _gaze, stripped));
    }

    std::string StateLine() const override
    {
        return Acore::StringFormat("aspects={} ({}) drunk={} forced={} marks={} gaze={} fed={} dives={} wraps={} "
            "brood={} oath={} prowlers={} venom_players={} lacerates={} feasts={} over_edge={}", _count,
            MaskNames(_mask), MaskNames(_drunk), MaskNames(_forced), _marks.size(), _gaze, _fed, _dives.size(),
            _wraps.size(), _brood.size(), _oath.size(), _prowlers.size(), _venom.size(), _lacerates, _feasts,
            _overEdge);
    }

    // ---- the adds' calls --------------------------------------------------------------------------------------------

    void Notify(AddEvent what, Creature* unit)
    {
        if (unit)
            _pending.push_back({ what, unit->GetGUID(), unit->GetPosition() });
    }

    // ---- `.dbtest zg hakkarhm <subcommand>` -------------------------------------------------------------------------

    char const* TestShriek(HakkarFight& fight)
    {
        if (_shriekEndAt != kNever)
            return "a Shriek is on its bar";
        StartShriek(fight, "test");
        return nullptr;
    }

    char const* TestDive(HakkarFight& fight)
    {
        return StartDive(fight, _divesStarted, "test") ? nullptr : "nobody to dive through, or the ledger is gone";
    }

    char const* TestWrap(HakkarFight& fight)
    {
        return StartWrap(fight, "test") ? nullptr : "nobody to wrap";
    }

    char const* TestBrood(HakkarFight& fight)
    {
        return SummonBrood(fight, fight.Sons(), "test") ? nullptr : "nobody to latch onto";
    }

    char const* TestProwlers(HakkarFight& fight)
    {
        return SpawnProwlers(fight, "test") ? nullptr : "no Mark and nobody on the deck";
    }

    char const* TestPass(HakkarFight& fight)
    {
        PassMarks(fight, "test", true);
        return _marks.empty() ? "nobody to mark" : nullptr;
    }

    char const* TestGaze(HakkarFight& fight, uint32 value)
    {
        if (!_meter.Active())
            return "the Gaze is not running (drink Bethekk first: `loa 4`)";
        _gaze = std::min<uint32>(value, Tune::kGazeMax);
        _meter.Set(fight.Hakkar(), _gaze);
        fight.Log("hm-gaze", Acore::StringFormat("set value={} (test)", _gaze));
        return nullptr;
    }

    // The loa's course runs from now (as if drunk at the last drink); its mark must be in force.
    char const* TestLoa(HakkarFight& fight, uint32 loa)
    {
        if (loa >= kLoaCount)
            return "loa 0-4 (Hir'eek, Hethiss, Shadra, Shirvallah, Bethekk)";
        if (!HasLoa(_mask, loa))
            return "that aspect is not in force this pull";
        _forced |= 1u << loa;
        _drunk |= 1u << loa;
        fight.Say(LoaText(loa));
        if (loa == LOA_BETHEKK)
            StartGaze(fight, "test");
        fight.Log("hm-drink", Acore::StringFormat("loa={} forced (test) courses={}", LoaName(loa),
            MaskNames(Courses(fight))));
        return nullptr;
    }

    uint32 Count() const { return _count; }

private:
    static npc_zg_hakkar_cocoon* CocoonAI(Creature* cocoon)
    {
        return cocoon && cocoon->IsAIEnabled ? dynamic_cast<npc_zg_hakkar_cocoon*>(cocoon->AI()) : nullptr;
    }

    uint32 Courses(HakkarFight& fight) const
    {
        uint32 const cycle = ZgHakkar::CycleOf(fight.FightMs());
        uint32 out = 0;
        for (uint32 loa = 0; loa < kLoaCount; ++loa)
            if (CourseInCycle(_mask, _forced, loa, cycle))
                out |= 1u << loa;
        return out;
    }

    // Rule 14: the deck's players, without the held (a wrapped player rides a cocoon).
    std::vector<Player*> FreeDeckPlayers(HakkarFight& fight)
    {
        std::vector<Player*> out;
        for (Player* p : fight.DeckPlayers())
            if (!p->GetVehicle())
                out.push_back(p);
        return out;
    }

    bool IsMark(Player const* p) const
    {
        return p && (p->HasAura(SPELL_MARK_HUNT) || p->HasAura(SPELL_MARK_GAZE));
    }

    // ---- the cycle ----

    void UpdateBeats(HakkarFight& fight, uint32 now)
    {
        uint32 const cycle = ZgHakkar::CycleOf(now);
        if (cycle != _cycle)
        {
            _cycle = cycle;
            _fired = 0;
        }
        uint32 const offset = ZgHakkar::OffsetIn(now);
        for (HmBeatAt const& b : _beats)
        {
            if (b.offsetMs > offset)
                break;
            uint32 const bit = 1u << uint32(b.beat);
            if (_fired & bit)
                continue;
            _fired |= bit;
            if (!HmBeatDue(b.beat, _mask, _forced, cycle))
                continue;
            switch (b.beat)
            {
                case HmBeat::Shriek:
                    StartShriek(fight, "cycle");
                    break;
                case HmBeat::DiveFirst:
                    StartDive(fight, 0, "cycle");
                    break;
                case HmBeat::DiveSecond:
                    StartDive(fight, 1, "cycle");
                    break;
                case HmBeat::Wrap:
                    StartWrap(fight, "cycle");
                    break;
            }
        }
    }

    void DrainPending(HakkarFight& fight)
    {
        if (_pending.empty())
            return;
        std::vector<Pending> pending;
        pending.swap(_pending);
        for (Pending const& e : pending)
            switch (e.what)
            {
                case AddEvent::CocoonOpened:
                    CocoonOpened(fight, e.unit);
                    break;
                case AddEvent::CocoonArrived:
                    CocoonArrived(fight, e.unit);
                    break;
                case AddEvent::DraggerDied:
                    DraggerDied(fight, e.unit, e.at);
                    break;
                case AddEvent::ProwlerDied:
                    ProwlerBurst(fight, e.at);
                    break;
            }
    }

    // ---- HK9 Deafening Shriek (Hir'eek's mark) ----

    void StartShriek(HakkarFight& fight, char const* why)
    {
        Creature* boss = fight.Hakkar();
        if (boss->CastSpell(boss, SPELL_SHRIEK_BAR, kBarCastFlags) != SPELL_CAST_OK)
            fight.Log("hm-shriek", "bar refused (the silence still lands)");
        fight.Say(TEXT_SHRIEK);
        MechanicRef ref = Mechanic::Quiet(boss, GuidSet(), Ms(0), Ms(Tune::kShriekCastMs));
        ref.Tag(TAG_SHRIEK);
        fight.Track(ref.Handle());
        _shriekEndAt = fight.FightMs() + Tune::kShriekCastMs;
        ++_shrieks;
        fight.LogCycle("hm-shriek", Acore::StringFormat("n={} why={}", _shrieks, why));
    }

    void ResolveShriek(HakkarFight& fight)
    {
        _shriekEndAt = kNever;
        Creature* boss = fight.Hakkar();
        uint32 silenced = 0;
        uint32 seen = 0;
        for (Player* p : fight.DeckPlayers())
        {
            ++seen;
            // Casting or channeling when it ends (instants are safe; ruling 15).
            if (p->IsNonMeleeSpellCast(false, false, true))
            {
                boss->CastSpell(p, SPELL_DEAFENED, true);
                ++silenced;
            }
        }
        _deafened += silenced;
        fight.LogCycle("hm-shriek", Acore::StringFormat("resolve deck={} deafened={}", seen, silenced));
    }

    // ---- HK10 the dives (Hir'eek's course) ----

    // Two targets (rule 25: his tank holds him, the wrapped ride a cocoon, the Marks hold their pools: all excluded),
    // the ledger's lane aims, the targets sent to their aims (Spot); the lanes show 2 s later, strike 2 s after that.
    bool StartDive(HakkarFight& fight, uint32 index, char const* why)
    {
        Creature* boss = fight.Hakkar();
        if (!fight.PoolLedger())
            return false;
        Unit const* tank = boss->GetVictim();
        std::vector<Player*> pool;
        std::vector<Player*> others;
        for (Player* p : FreeDeckPlayers(fight))
            (p == tank || IsMark(p) ? others : pool).push_back(p);
        Acore::Containers::RandomShuffle(pool);
        if (pool.size() > Tune::kDiveLanes)
        {
            others.insert(others.end(), pool.begin() + Tune::kDiveLanes, pool.end());
            pool.resize(Tune::kDiveLanes);
        }
        if (pool.empty())
        {
            fight.LogCycle("hm-dive", Acore::StringFormat("skipped why={} (nobody to dive through)", why));
            return false;
        }
        Position const origin = boss->GetPosition();
        BossMechanics::Pools::LaneAimRule rule;
        rule.Lanes(pool.size()).Length(Tune::kDiveLengthYd).Width(Tune::kDiveWidthYd).AimAt(Tune::kDiveAimYd)
            .MaxStacks(Tune::kDiveMaxStacks).KeepGood(Tune::kDiveKeepGood).BoilBelow(Tune::kDiveBoilBelow);
        for (Player* p : others)
            rule.Avoid(BossMechanics::Geo::Vec3{ p->GetPositionX(), p->GetPositionY(), p->GetPositionZ() });
        std::vector<BossMechanics::Pools::LaneAim> const aims = Mechanic::PoolLaneAims(boss, fight.PoolLedger(),
            origin, rule);

        Dive d;
        d.index = index;
        d.origin = origin;
        std::unordered_map<ObjectGuid, Position> spots;
        for (std::size_t i = 0; i < pool.size(); ++i)
        {
            DiveLane lane;
            lane.target = pool[i]->GetGUID();
            if (i < aims.size())
            {
                lane.bearing = aims[i].bearing;
                lane.aim = aims[i].aim;
            }
            else
            {
                // No aim from the ledger: the lane straight through the player where they stand.
                lane.bearing = BearingTo(origin.GetPositionX(), origin.GetPositionY(), pool[i]->GetPositionX(),
                    pool[i]->GetPositionY());
                lane.aim = BossMechanics::Geo::Vec3{ pool[i]->GetPositionX(), pool[i]->GetPositionY(),
                    pool[i]->GetPositionZ() };
            }
            spots[lane.target] = Position(lane.aim.x, lane.aim.y, lane.aim.z);
            d.lanes.push_back(lane);
        }
        MechanicRef spot = Mechanic::Spot(boss, spots, Ms(DiveLeadMs()));
        if (spot.IsValid())
        {
            spot.Tag(TAG_DIVE);
            fight.Track(spot.Handle());
        }
        uint32 const now = fight.FightMs();
        d.lineAt = now + Tune::kDiveAimLeadMs;
        d.strikeAt = now + DiveLeadMs();
        _dives.push_back(d);
        ++_divesStarted;
        std::string detail;
        for (DiveLane const& lane : d.lanes)
            detail += Acore::StringFormat(" lane={:.0f}deg aim=({:.1f},{:.1f})", lane.bearing * 180.f / float(M_PI),
                lane.aim.x, lane.aim.y);
        fight.LogCycle("hm-dive", Acore::StringFormat("aim n={} why={} targets={} aims={}{}", _divesStarted, why,
            d.lanes.size(), aims.size(), detail));
        return true;
    }

    void UpdateDives(HakkarFight& fight, uint32 now)
    {
        for (auto it = _dives.begin(); it != _dives.end();)
        {
            if (!it->lined && now >= it->lineAt)
                ShowLanes(fight, *it);
            if (!it->struck && now >= it->strikeAt)
                Strike(fight, *it);
            if (it->struck && now >= it->returnAt)
            {
                Creature* boss = fight.Hakkar();
                boss->GetMotionMaster()->Clear();
                if (Unit* victim = boss->GetVictim())
                    boss->GetMotionMaster()->MoveChase(victim);
                _diving = false;
                it = _dives.erase(it);
                continue;
            }
            ++it;
        }
    }

    // He leaves his tank: he stands, faces the first lane, and the lanes show (the 2 s warning).
    void ShowLanes(HakkarFight& fight, Dive& d)
    {
        d.lined = true;
        Creature* boss = fight.Hakkar();
        fight.HoldMelee(d.strikeAt + uint32(1000.f * Tune::kDiveLengthYd / Tune::kDiveSpeed)
            + Tune::kDiveReturnGraceMs);
        boss->StopMoving();
        boss->GetMotionMaster()->Clear();
        boss->GetMotionMaster()->MoveIdle();
        _diving = true;
        if (!d.lanes.empty())
            boss->SetFacingTo(d.lanes.front().bearing);
        for (DiveLane const& lane : d.lanes)
        {
            MechanicRef ref = Mechanic::Line(boss, d.origin, lane.bearing, Tune::kDiveLengthYd, Tune::kDiveWidthYd,
                Ms(Tune::kDiveWarnMs));
            if (!ref.IsValid())
                continue;
            ref.Damage(Tune::kDivePct).TankDamage(Tune::kDivePct).School(SPELL_SCHOOL_NORMAL).Spell(SPELL_DIVE_HIT)
                .Rider(SPELL_DIVE_KNOCKDOWN).Weakened().ZTolerance(10.f).Color(BossMechanics::Color::Red)
                .Tag(TAG_DIVE);
            fight.Track(ref.Handle());
        }
        fight.Say(TEXT_DIVE);
    }

    // The strike: the pools under the lanes boil away (Noxious Fumes on everyone), the lanes burn 15 s, he charges the
    // first lane to where the deck still holds him, Hir'eek's shade flies the second.
    void Strike(HakkarFight& fight, Dive& d)
    {
        d.struck = true;
        Creature* boss = fight.Hakkar();
        BossMechanics::Geo::Vec3 const origin{ d.origin.GetPositionX(), d.origin.GetPositionY(),
            d.origin.GetPositionZ() };
        std::vector<uint32> boil;
        uint32 stacks = 0;
        if (BossMechanics::Pools::State const* s = fight.Pools())
        {
            for (DiveLane const& lane : d.lanes)
                for (uint32 id : BossMechanics::Pools::Crossed(*s, origin, lane.bearing, Tune::kDiveLengthYd,
                    Tune::kDiveWidthYd, BossMechanics::Pools::kForever))
                    if (std::find(boil.begin(), boil.end(), id) == boil.end())
                        boil.push_back(id);
            stacks = BossMechanics::Pools::FumesStacks(*s, boil);
        }
        uint32 removed = 0;
        for (uint32 id : boil)
            if (fight.RemovePool(id, "boiled"))
                ++removed;
        uint32 fumed = 0;
        if (stacks)
            for (Player* p : fight.DeckPlayers())
            {
                DungeonKit::AddStacks(p, SPELL_NOXIOUS_FUMES, int32(stacks), boss, Tune::kFumesMaxStacks);
                ++fumed;
            }
        _boiled += removed;
        _fumesGiven += stacks;

        for (DiveLane const& lane : d.lanes)
        {
            MechanicRef wake = Mechanic::Line(boss, d.origin, lane.bearing, Tune::kDiveLengthYd, Tune::kDiveWidthYd,
                Ms(0));
            if (!wake.IsValid())
                continue;
            wake.Persistent(Ms(Tune::kWakeMs), Ms(Tune::kWakeTickMs)).Damage(Tune::kWakePct)
                .TankDamage(Tune::kWakePct).School(SPELL_SCHOOL_FIRE).Spell(SPELL_WAKE_BURN).ZTolerance(10.f)
                .Color(BossMechanics::Color::Orange).Tag(TAG_WAKE);
            fight.Track(wake.Handle());
        }

        uint32 flyMs = 0;
        if (!d.lanes.empty())
        {
            float const bearing = d.lanes.front().bearing;
            float const yd = LaneOnDeckYd(origin.x, origin.y, bearing, Tune::kDiveLengthYd, Tune::kDiveEdgeInsetYd);
            if (yd >= 1.f)
            {
                Position const end = fight.OnDeckFloor(origin.x + std::cos(bearing) * yd,
                    origin.y + std::sin(bearing) * yd, d.origin);
                boss->CastSpell(boss, SPELL_DIVE_LOOK, true);
                boss->GetMotionMaster()->Clear();
                boss->GetMotionMaster()->MovePoint(kPointDive, end.GetPositionX(), end.GetPositionY(),
                    end.GetPositionZ(), FORCED_MOVEMENT_NONE, Tune::kDiveSpeed, bearing, false);
                flyMs = uint32(1000.f * yd / Tune::kDiveSpeed);
            }
        }
        if (d.lanes.size() > 1)
        {
            DiveLane const& lane = d.lanes[1];
            Position const from(origin.x, origin.y, origin.z + Tune::kShadeHeightYd, lane.bearing);
            uint32 const shadeMs = uint32(1000.f * Tune::kDiveLengthYd / Tune::kDiveSpeed) + 1000;
            if (Creature* shade = boss->SummonCreature(NPC_HIREEK_SHADE, from, TEMPSUMMON_TIMED_DESPAWN, shadeMs))
            {
                shade->SetCanFly(true);
                shade->SetDisableGravity(true);
                shade->CastSpell(shade, SPELL_DIVE_LOOK, true);
                shade->GetMotionMaster()->MovePoint(kPointShade,
                    origin.x + std::cos(lane.bearing) * Tune::kDiveLengthYd,
                    origin.y + std::sin(lane.bearing) * Tune::kDiveLengthYd, from.GetPositionZ(),
                    FORCED_MOVEMENT_NONE, Tune::kDiveSpeed, lane.bearing, false);
            }
        }
        uint32 const now = fight.FightMs();
        d.returnAt = now + flyMs + Tune::kDiveReturnGraceMs;
        fight.HoldMelee(d.returnAt);
        ++_divesStruck;
        fight.LogCycle("hm-dive", Acore::StringFormat("strike n={} lanes={} boiled={} fumes_stacks={} fumed={} "
            "charge={}ms pools={}", _divesStruck, d.lanes.size(), removed, stacks, fumed, flyMs,
            fight.Pools() ? fight.Pools()->pools.size() : 0));
    }

    // ---- HK11 Venom (Hethiss's mark), HK12 the Serpent's Blood (course) ----

    void VenomBeat(HakkarFight& fight)
    {
        if (!HasLoa(_mask, LOA_HETHISS))
            return;
        Creature* boss = fight.Hakkar();
        for (Player* p : fight.DeckPlayers())
        {
            if (!fight.PoolAt(p->GetPosition()))
                continue;
            if (uint32 const n = _venom[p->GetGUID().GetRawValue()].Add(ZgHakkar::Tune::kBeatMs))
            {
                DungeonKit::AddStacks(p, SPELL_VENOM, int32(n), boss, Tune::kVenomMaxStacks);
                _venomGiven += n;
            }
        }
    }

    void SerpentBeat(HakkarFight& fight)
    {
        if (!fight.Drinking() || !CourseAtDrink(_mask, _forced, LOA_HETHISS, fight.DrinksStarted()))
            return;
        std::vector<uint32> grow;
        for (Player* p : fight.DeckPlayers())
            if (BossMechanics::Pools::Pool const* pool = fight.PoolAt(p->GetPosition()))
                if (BossMechanics::Pools::Good(*pool) && !_grownThisDrink.count(pool->id)
                    && std::find(grow.begin(), grow.end(), pool->id) == grow.end())
                    grow.push_back(pool->id);
        for (uint32 id : grow)
        {
            _grownThisDrink.insert(id);
            float const r = fight.GrowPool(id, Tune::kSerpentGrowYd, "serpent");
            if (r > 0.f)
            {
                ++_grown;
                fight.LogCycle("hm-serpent", Acore::StringFormat("pool={} r={:.1f} drink={}", id, r,
                    fight.DrinksStarted()));
            }
        }
    }

    // ---- HK13 the Brood (Shadra's mark) ----

    bool SummonBrood(HakkarFight& fight, std::vector<Creature*> const& near, char const* why)
    {
        Creature* boss = fight.Hakkar();
        std::vector<Player*> deck = FreeDeckPlayers(fight);
        if (deck.empty())
            return false;
        uint32 const n = fight.Targets(Tune::kBroodPerK);
        uint32 made = 0;
        for (uint32 i = 0; i < n; ++i)
        {
            Position at = near.empty() ? boss->GetPosition() : near[i % near.size()]->GetPosition();
            float const a = frand(0.f, 2.f * float(M_PI));
            at = fight.OnDeckFloor(at.GetPositionX() + std::cos(a) * Tune::kBroodSpawnOffsetYd,
                at.GetPositionY() + std::sin(a) * Tune::kBroodSpawnOffsetYd, at);
            Creature* brood = boss->SummonCreature(NPC_SPAWN_OF_SHADRA, at, TEMPSUMMON_MANUAL_DESPAWN);
            if (!brood)
                continue;
            fight.Frame().ApplyAddHealth(brood, Tune::kBroodHealth);
            Player* target = Acore::Containers::SelectRandomContainerElement(deck);
            _brood.push_back({ brood->GetGUID(), target->GetGUID(), false });
            brood->GetMotionMaster()->MoveFollow(target, 1.f, frand(0.f, 2.f * float(M_PI)));
            ++made;
        }
        _broodUp += made;
        fight.LogCycle("hm-brood", Acore::StringFormat("n={} of={} why={} health={}", made, n, why,
            Tune::kBroodHealth));
        return made > 0;
    }

    // Each second: a Spawn within reach of its player bites (20%); a lost player is replaced by a random one.
    void BroodBeat(HakkarFight& fight)
    {
        Map* map = fight.Hakkar()->GetMap();
        std::vector<Player*> deck;
        for (auto it = _brood.begin(); it != _brood.end();)
        {
            Creature* brood = map->GetCreature(it->unit);
            if (!brood || !brood->IsAlive())
            {
                it = _brood.erase(it);
                continue;
            }
            Player* target = ObjectAccessor::GetPlayer(*brood, it->target);
            if (!target || !target->IsAlive() || target->GetMap() != map)
            {
                if (deck.empty())
                    deck = FreeDeckPlayers(fight);
                if (deck.empty())
                {
                    ++it;
                    continue;
                }
                target = Acore::Containers::SelectRandomContainerElement(deck);
                it->target = target->GetGUID();
                it->latched = false;
                brood->GetMotionMaster()->MoveFollow(target, 1.f, frand(0.f, 2.f * float(M_PI)));
            }
            if (brood->GetExactDist2d(target) <= Tune::kBroodLatchYd)
            {
                it->latched = true;
                brood->CastSpell(target, SPELL_BROOD_BITE, true);
            }
            ++it;
        }
    }

    // ---- HK14 Wrapped for the Feast (Shadra's course) ----

    // 1 per 5 of the deck (rule 25: his tank holds him, the Marks hold their pools, the wrapped already ride).
    bool StartWrap(HakkarFight& fight, char const* why)
    {
        Creature* boss = fight.Hakkar();
        Unit const* tank = boss->GetVictim();
        std::vector<Player*> pool;
        for (Player* p : FreeDeckPlayers(fight))
            if (p != tank && !IsMark(p))
                pool.push_back(p);
        Acore::Containers::RandomShuffle(pool);
        uint32 const n = fight.Targets(Tune::kWrapPerK);
        if (pool.size() > n)
            pool.resize(n);
        uint32 const now = fight.FightMs();
        uint32 made = 0;
        float longest = 0.f;
        for (Player* p : pool)
        {
            ZgHakkar::Vec2 const edge = NearestDropPoint(p->GetPositionX(), p->GetPositionY());
            float const facing = std::atan2(edge.y - p->GetPositionY(), edge.x - p->GetPositionX());
            Position const at(p->GetPositionX(), p->GetPositionY(), p->GetPositionZ(), facing);
            Creature* cocoon = boss->SummonCreature(NPC_COCOON, at, TEMPSUMMON_MANUAL_DESPAWN);
            npc_zg_hakkar_cocoon* ai = CocoonAI(cocoon);
            if (!cocoon || !ai || !ai->Seat(p))
            {
                if (cocoon)
                    cocoon->DespawnOrUnsummon();
                continue;
            }
            fight.Frame().ApplyAddHealth(cocoon, Tune::kCocoonHealth);
            Position const ahead = fight.OnDeckFloor(at.GetPositionX() + std::cos(facing) * Tune::kDraggerLeadYd,
                at.GetPositionY() + std::sin(facing) * Tune::kDraggerLeadYd, at);
            Wrap w;
            w.player = p->GetGUID();
            w.cocoon = cocoon->GetGUID();
            w.dragAt = now + Tune::kDragDelayMs;
            if (Creature* dragger = boss->SummonCreature(NPC_DRAGGER, Position(ahead.GetPositionX(),
                ahead.GetPositionY(), ahead.GetPositionZ(), facing), TEMPSUMMON_MANUAL_DESPAWN))
            {
                fight.Frame().ApplyAddHealth(dragger, Tune::kDraggerHealth);
                dragger->GetMotionMaster()->MoveFollow(cocoon, Tune::kDraggerLeadYd, 0.f);
                w.dragger = dragger->GetGUID();
            }
            _wraps.push_back(w);
            fight.Say(TEXT_WRAP, p);
            longest = std::max(longest, DragSeconds(p->GetPositionX(), p->GetPositionY()));
            ++made;
        }
        _wrapsMade += made;
        fight.LogCycle("hm-wrap", Acore::StringFormat("n={} of={} why={} cocoon={} spider={} longest_drag={:.1f}s",
            made, n, why, Tune::kCocoonHealth, Tune::kDraggerHealth, longest));
        return made > 0;
    }

    // Each second: the drag starts 2 s after the wrap (its spider alive); an empty cocoon (its player died) opens.
    void WrapBeat(HakkarFight& fight, uint32 now)
    {
        Map* map = fight.Hakkar()->GetMap();
        for (Wrap& w : _wraps)
        {
            Creature* cocoon = map->GetCreature(w.cocoon);
            npc_zg_hakkar_cocoon* ai = CocoonAI(cocoon);
            if (!cocoon || !cocoon->IsAlive() || !ai)
                continue;
            Player* p = ObjectAccessor::GetPlayer(*cocoon, w.player);
            if (!p || !p->IsAlive() || (now >= w.dragAt && !DungeonKit::HasPassenger(cocoon)))
            {
                ai->Release();
                cocoon->DespawnOrUnsummon();
                Notify(AddEvent::CocoonOpened, cocoon);
                continue;
            }
            if (w.dragging || now < w.dragAt)
                continue;
            Creature* dragger = map->GetCreature(w.dragger);
            if (!dragger || !dragger->IsAlive())
                continue;
            // The drop's edge, half a yard short (a point on the outline may test outside it: the floor fallback keeps
            // the cocoon's own height there).
            ZgHakkar::Vec2 const e = DragEnd(cocoon->GetPositionX(), cocoon->GetPositionY());
            Position const edge = fight.OnDeckFloor(e.x, e.y, Position(e.x, e.y, cocoon->GetPositionZ()));
            ai->Drag(edge);
            w.dragging = true;
            fight.LogCycle("hm-wrap", Acore::StringFormat("drag player={} edge=({:.1f},{:.1f}) yd={:.1f}", p->GetName(),
                e.x, e.y, cocoon->GetExactDist2d(edge.GetPositionX(), edge.GetPositionY())));
        }
    }

    Wrap* WrapOf(ObjectGuid const& unit)
    {
        for (Wrap& w : _wraps)
            if (w.cocoon == unit || w.dragger == unit)
                return &w;
        return nullptr;
    }

    void EraseWrap(ObjectGuid const& cocoon)
    {
        std::erase_if(_wraps, [&cocoon](Wrap const& w) { return w.cocoon == cocoon; });
    }

    // Cut free: the player stands where the cocoon fell; a living spider latches onto them as a Spawn would.
    void CocoonOpened(HakkarFight& fight, ObjectGuid const& cocoon)
    {
        Wrap* w = WrapOf(cocoon);
        if (!w)
            return;
        Map* map = fight.Hakkar()->GetMap();
        Player* p = ObjectAccessor::GetPlayer(map, w->player);
        if (Creature* dragger = map->GetCreature(w->dragger))
            if (dragger->IsAlive())
            {
                Player* target = p && p->IsAlive() ? p : nullptr;
                if (!target)
                {
                    std::vector<Player*> deck = FreeDeckPlayers(fight);
                    if (!deck.empty())
                        target = Acore::Containers::SelectRandomContainerElement(deck);
                }
                if (target)
                {
                    dragger->GetMotionMaster()->Clear();
                    dragger->GetMotionMaster()->MoveFollow(target, 1.f, frand(0.f, 2.f * float(M_PI)));
                    _brood.push_back({ dragger->GetGUID(), target->GetGUID(), false });
                }
            }
        ++_cutFree;
        fight.LogCycle("hm-wrap", Acore::StringFormat("cut-free player={} alive={}", p ? p->GetName() : "-",
            p && p->IsAlive() ? 1 : 0));
        EraseWrap(cocoon);
    }

    // Over the edge (section 7 #22 A: a scripted death, never physics): the cocoon opens at the edge and the player
    // dies there; the spider goes over with them (no pool).
    void CocoonArrived(HakkarFight& fight, ObjectGuid const& cocoonGuid)
    {
        Wrap* w = WrapOf(cocoonGuid);
        if (!w)
            return;
        Creature* boss = fight.Hakkar();
        Map* map = boss->GetMap();
        Creature* cocoon = map->GetCreature(cocoonGuid);
        Player* p = ObjectAccessor::GetPlayer(map, w->player);
        if (npc_zg_hakkar_cocoon* ai = CocoonAI(cocoon))
            ai->Release();
        if (p && p->IsAlive())
        {
            boss->CastSpell(p, SPELL_OVER_THE_EDGE, true);
            fight.Say(TEXT_OVER_THE_EDGE, p);
        }
        if (cocoon)
            cocoon->DespawnOrUnsummon(Milliseconds(500));
        if (Creature* dragger = map->GetCreature(w->dragger))
            dragger->DespawnOrUnsummon(Milliseconds(500));
        ++_overEdge;
        fight.LogCycle("hm-wrap", Acore::StringFormat("over-the-edge player={}", p ? p->GetName() : "-"));
        EraseWrap(cocoonGuid);
    }

    // Rulings 142, 143: a dragging spider leaves a 4 yd poison pool where it dies; its cocoon stops where it is.
    void DraggerDied(HakkarFight& fight, ObjectGuid const& dragger, Position const& at)
    {
        uint32 const pool = fight.AddPool(at, Tune::kSpiderPoolYd, nullptr, "spider");
        if (pool)
            ++_spiderPools;
        Map* map = fight.Hakkar()->GetMap();
        Wrap* w = WrapOf(dragger);
        if (w && w->dragger == dragger)
        {
            if (npc_zg_hakkar_cocoon* ai = CocoonAI(map->GetCreature(w->cocoon)))
                ai->Pause();
            w->dragging = true;     // no drag without its spider
        }
        fight.LogCycle("hm-wrap", Acore::StringFormat("spider-died pool={} at=({:.1f},{:.1f}) wrap={}", pool,
            at.GetPositionX(), at.GetPositionY(), w ? 1 : 0));
    }

    // ---- HK16 the Oath (Shirvallah's course) ----

    void SwearOath(HakkarFight& fight, std::vector<Creature*> const& sons, uint32 wave)
    {
        BossMechanics::KillTogetherSpec spec;
        for (Creature* son : sons)
        {
            _oath.push_back({ son->GetGUID().GetRawValue(), wave, false, 0 });
            spec.units.push_back(son->GetGUID());
        }
        spec.priority = 1;
        spec.who = BossMechanics::Who::Dps;
        spec.levelPct = Tune::kOathLevelPct;
        spec.floorPct = Tune::kOathFloorPct;
        Mechanic::EditDescriptor(fight.Hakkar(), [spec](BossMechanics::Descriptor& d)
        {
            Mechanic::AddKillTogether(d, spec);
        });
        fight.Say(TEXT_OATH);
        ++_oathsSworn;
        fight.LogCycle("hm-oath", Acore::StringFormat("sworn wave={} sons={}", wave, sons.size()));
    }

    OathMember* OathOf(Creature const* son)
    {
        if (!son)
            return nullptr;
        uint64 const raw = son->GetGUID().GetRawValue();
        for (OathMember& m : _oath)
            if (m.son == raw)
                return &m;
        return nullptr;
    }

    uint32 FallenIn(uint32 wave) const
    {
        uint32 n = 0;
        for (OathMember const& m : _oath)
            if (m.wave == wave && m.fallen)
                ++n;
        return n;
    }

    // Thekal's TK1 lie-down: unselectable, passive, lying dead at 1 health.
    static void LayDown(Creature* son)
    {
        son->InterruptNonMeleeSpells(true);
        son->SetUnitFlag(UNIT_FLAG_NOT_SELECTABLE);
        son->SetReactState(REACT_PASSIVE);
        son->AttackStop();
        son->StopMoving();
        son->GetMotionMaster()->Clear();
        son->GetMotionMaster()->MoveIdle();
        son->SetStandState(UNIT_STAND_STATE_DEAD);
    }

    static void StandUp(Creature* son)
    {
        son->SetStandState(UNIT_STAND_STATE_STAND);
        son->RemoveUnitFlag(UNIT_FLAG_NOT_SELECTABLE);
        son->SetFullHealth();
        son->SetReactState(REACT_AGGRESSIVE);
        if (Unit* victim = son->SelectVictim())
            son->AI()->AttackStart(victim);
    }

    // Each second: a wave all fallen dies together (its pools laid by D10); a Son fallen 10 s rises at full health.
    void OathBeat(HakkarFight& fight, uint32 now)
    {
        if (_oath.empty())
            return;
        Creature* boss = fight.Hakkar();
        Map* map = boss->GetMap();
        std::set<uint32> waves;
        for (OathMember const& m : _oath)
        {
            waves.insert(m.wave);
            if (m.fallen)
                if (Creature* son = map->GetCreature(ObjectGuid(m.son)))
                    if (son->IsAlive() && son->GetHealth() > 1)
                        son->SetHealth(1);
        }
        for (uint32 wave : waves)
        {
            std::vector<uint64> rise;
            OathVerdict const v = JudgeOath(_oath, wave, now, &rise);
            if (v == OathVerdict::Kept)
            {
                std::vector<ObjectGuid> kill;
                for (OathMember const& m : _oath)
                    if (m.wave == wave)
                        kill.push_back(ObjectGuid(m.son));
                std::erase_if(_oath, [wave](OathMember const& m) { return m.wave == wave; });
                for (ObjectGuid const& guid : kill)
                    if (Creature* son = map->GetCreature(guid))
                        if (son->IsAlive())
                        {
                            son->SetStandState(UNIT_STAND_STATE_STAND);
                            Unit::Kill(boss, son);
                        }
                ++_oathsKept;
                fight.LogCycle("hm-oath", Acore::StringFormat("kept wave={} sons={}", wave, kill.size()));
            }
            else if (v == OathVerdict::Rise)
            {
                for (uint64 raw : rise)
                {
                    for (OathMember& m : _oath)
                        if (m.son == raw)
                        {
                            m.fallen = false;
                            m.fallenAt = 0;
                        }
                    if (Creature* son = map->GetCreature(ObjectGuid(raw)))
                        if (son->IsAlive())
                        {
                            StandUp(son);
                            son->CastSpell(son, SPELL_OATH_RISE, true);
                            ++_risen;
                        }
                }
                fight.Say(TEXT_OATH_RISE);
                fight.LogCycle("hm-oath", Acore::StringFormat("risen wave={} n={}", wave, rise.size()));
            }
        }
    }

    // ---- HK15 Lacerate's per-tank clock ----

    void LacerateClean(uint32 now)
    {
        std::erase_if(_lacerateAt, [now](auto const& kv) { return kv.second + Tune::kLacerateEveryMs < now; });
    }

    // ---- HK17 the Hunt (Bethekk's mark), HK18 the Gaze (course) ----

    bool ValidMark(Player const* p) const
    {
        return p && p->IsInWorld() && p->IsAlive() && p->HasAura(_markSpell);
    }

    std::vector<Player*> LiveMarks(HakkarFight& fight)
    {
        std::vector<Player*> out;
        for (ObjectGuid const& guid : _marks)
        {
            Player* p = ObjectAccessor::GetPlayer(fight.Hakkar()->GetMap(), guid);
            if (ValidMark(p))
                out.push_back(p);
        }
        return out;
    }

    // `full`: every Mark passes to someone new (the 30 s pass); else only the missing ones are given (a Mark died or
    // left). Never his tank, never a wrapped player (rule 25).
    void PassMarks(HakkarFight& fight, char const* why, bool full)
    {
        Creature* boss = fight.Hakkar();
        Map* map = boss->GetMap();
        std::vector<ObjectGuid> keep;
        for (ObjectGuid const& guid : _marks)
        {
            Player* p = ObjectAccessor::GetPlayer(map, guid);
            if (full || !ValidMark(p))
            {
                if (p)
                {
                    p->RemoveAurasDueToSpell(SPELL_MARK_HUNT);
                    p->RemoveAurasDueToSpell(SPELL_MARK_GAZE);
                }
                continue;
            }
            keep.push_back(guid);
        }
        uint32 const need = _markCount > keep.size() ? _markCount - uint32(keep.size()) : 0;
        Unit const* tank = boss->GetVictim();
        std::vector<MarkCandidate> candidates;
        for (Player* p : FreeDeckPlayers(fight))
        {
            if (p == tank || std::find(keep.begin(), keep.end(), p->GetGUID()) != keep.end())
                continue;
            uint64 const raw = p->GetGUID().GetRawValue();
            MarkCandidate c;
            c.guid = raw;
            c.tank = p->HasTankSpec();
            c.markedNow = std::find(_marks.begin(), _marks.end(), p->GetGUID()) != _marks.end();
            c.markedBefore = _everMarked.count(raw) != 0;
            candidates.push_back(c);
        }
        std::vector<uint64> const picks = PickMarks(candidates, need,
            [](uint32 n) { return n ? urand(0, n - 1) : 0u; });
        _marks = keep;
        for (uint64 raw : picks)
            if (Player* p = ObjectAccessor::GetPlayer(map, ObjectGuid(raw)))
            {
                boss->AddAura(_markSpell, p);
                _marks.push_back(p->GetGUID());
                _everMarked.insert(raw);
                fight.Say(TEXT_HUNT, p);
                ++_marksGiven;
            }
        RetargetProwlers(fight);
        if (full || !picks.empty())
            fight.LogCycle("hm-marks", Acore::StringFormat("pass why={} full={} kept={} new={} marks={} spell={}", why,
                full ? 1 : 0, keep.size(), picks.size(), _marks.size(),
                _markSpell == SPELL_MARK_GAZE ? "gaze" : "hunt"));
    }

    void StartGaze(HakkarFight& fight, char const* why)
    {
        if (_meter.Active())
            return;
        Creature* boss = fight.Hakkar();
        for (ObjectGuid const& guid : _marks)
            if (Player* p = ObjectAccessor::GetPlayer(boss->GetMap(), guid))
                p->RemoveAurasDueToSpell(SPELL_MARK_HUNT);
        _marks.clear();
        _markSpell = SPELL_MARK_GAZE;
        _markCount = Tune::kGazeMarks;
        DungeonKit::MeterSpec meter;
        meter.power = POWER_ENERGY;
        meter.max = Tune::kGazeMax;
        meter.wrap = false;
        meter.mirrorAura = SPELL_GAZE_MIRROR;
        _meter.Begin(boss, meter);
        _gaze = 0;
        PassMarks(fight, why, false);
        fight.LogCycle("hm-gaze", Acore::StringFormat("begins why={} marks={}", why, _marks.size()));
    }

    void HuntBeat(HakkarFight& fight, uint32 now)
    {
        if (!HasLoa(_mask, LOA_BETHEKK))
            return;
        if (now >= _passAt)
        {
            PassMarks(fight, "pass", true);
            _passAt = NextMarkPassMs(now);
        }
        else if (_passAt != kNever && now >= Tune::kMarkFirstMs && LiveMarks(fight).size() < _markCount)
            PassMarks(fight, "refill", false);
        if (now >= _prowlerAt)
        {
            SpawnProwlers(fight, "cycle");
            _prowlerAt += Tune::kProwlerEveryMs;
            if (_prowlerAt <= now)
                _prowlerAt = now + Tune::kProwlerEveryMs;
        }
        ProwlerBeat(fight, now);
    }

    Player* NearestMark(HakkarFight& fight, Creature const* from)
    {
        Player* best = nullptr;
        for (Player* p : LiveMarks(fight))
            if (!best || from->GetExactDist(p) < from->GetExactDist(best))
                best = p;
        return best;
    }

    bool SpawnProwlers(HakkarFight& fight, char const* why)
    {
        Creature* boss = fight.Hakkar();
        std::vector<ZgHakkar::Vec2> const& spots = ZgHakkar::SonSpots();
        std::vector<Player*> marks = LiveMarks(fight);
        std::vector<Player*> deck = FreeDeckPlayers(fight);
        if (spots.empty() || (marks.empty() && deck.empty()))
            return false;
        uint32 const n = fight.Targets(Tune::kProwlerPerK);
        uint32 made = 0;
        for (uint32 i = 0; i < n; ++i)
        {
            ZgHakkar::Vec2 const s = spots[urand(0, uint32(spots.size()) - 1)];
            Position at = fight.OnDeckFloor(s.x, s.y, boss->GetPosition());
            Creature* prowler = boss->SummonCreature(NPC_PROWLER, at, TEMPSUMMON_MANUAL_DESPAWN);
            if (!prowler)
                continue;
            fight.Frame().ApplyAddHealth(prowler, Tune::kProwlerHealth);
            Player* target = !marks.empty() ? marks[(_prowlersUp + i) % marks.size()]
                : Acore::Containers::SelectRandomContainerElement(deck);
            _prowlers.push_back({ prowler->GetGUID(), target->GetGUID(), 0 });
            prowler->GetMotionMaster()->MoveChase(target);
            ++made;
        }
        _prowlersUp += made;
        fight.LogCycle("hm-prowlers", Acore::StringFormat("n={} of={} why={} marks={} health={}", made, n, why,
            marks.size(), Tune::kProwlerHealth));
        return made > 0;
    }

    void RetargetProwlers(HakkarFight& fight)
    {
        Map* map = fight.Hakkar()->GetMap();
        for (Prowler& pr : _prowlers)
        {
            Creature* prowler = map->GetCreature(pr.unit);
            if (!prowler || !prowler->IsAlive())
                continue;
            Player* current = ObjectAccessor::GetPlayer(map, pr.target);
            if (ValidMark(current))
                continue;
            if (Player* mark = NearestMark(fight, prowler))
            {
                pr.target = mark->GetGUID();
                prowler->GetMotionMaster()->MoveChase(mark);
            }
        }
    }

    // Each second: a prowler at its Mark bites every 2 s; one whose prey is gone takes the nearest Mark (else the
    // nearest player).
    void ProwlerBeat(HakkarFight& fight, uint32 now)
    {
        Map* map = fight.Hakkar()->GetMap();
        for (auto it = _prowlers.begin(); it != _prowlers.end();)
        {
            Creature* prowler = map->GetCreature(it->unit);
            if (!prowler || !prowler->IsAlive())
            {
                it = _prowlers.erase(it);
                continue;
            }
            Player* target = ObjectAccessor::GetPlayer(map, it->target);
            if (!target || !target->IsAlive())
            {
                target = NearestMark(fight, prowler);
                if (!target)
                {
                    std::vector<Player*> deck = FreeDeckPlayers(fight);
                    if (!deck.empty())
                        target = Acore::Containers::SelectRandomContainerElement(deck);
                }
                if (target)
                {
                    it->target = target->GetGUID();
                    prowler->GetMotionMaster()->MoveChase(target);
                }
            }
            if (target && now >= it->biteAt && prowler->GetExactDist2d(target) <= Tune::kProwlerBiteYd)
            {
                prowler->CastSpell(target, SPELL_PROWLER_BITE, true);
                it->biteAt = now + Tune::kProwlerBiteEveryMs;
            }
            ++it;
        }
    }

    // The burst 2 s after a prowler's death, where it fell (a red 6 yd circle; BM's disc is the tell).
    void ProwlerBurst(HakkarFight& fight, Position const& at)
    {
        MechanicRef ref = Mechanic::Circle(fight.Hakkar(), at, Tune::kBurstRadiusYd, Ms(Tune::kBurstDelayMs));
        if (!ref.IsValid())
            return;
        ref.Damage(Tune::kBurstPct).TankDamage(Tune::kBurstPct).School(SPELL_SCHOOL_SHADOW)
            .Spell(SPELL_PROWLER_BURST).ZTolerance(8.f).Color(BossMechanics::Color::Red).Tag(TAG_BURST);
        fight.Track(ref.Handle());
        ++_bursts;
        fight.LogCycle("hm-burst", Acore::StringFormat("at=({:.1f},{:.1f}) n={}", at.GetPositionX(), at.GetPositionY(),
            _bursts));
    }

    // Each second: +1 a Mark in the open, -1 while every Mark is hidden; at 100 a Mark dies and he is Fed.
    void GazeBeat(HakkarFight& fight)
    {
        if (!_meter.Active())
            return;
        Creature* boss = fight.Hakkar();
        std::vector<Player*> open;
        for (Player* p : LiveMarks(fight))
            if (!fight.PoolAt(p->GetPosition()))
                open.push_back(p);
        uint32 const before = _gaze;
        _gaze = GazeStep(_gaze, uint32(open.size()));
        if (before < Tune::kGazeNarrowsAt && _gaze >= Tune::kGazeNarrowsAt)
            fight.Say(TEXT_GAZE_NARROWS);
        if (_gaze >= Tune::kGazeMax)
            Feast(fight, open);
        _meter.Set(boss, _gaze);
        _meter.Reassert(boss);
        if (_fed && DungeonKit::Stacks(boss, SPELL_FED) != _fed)
            DungeonKit::AddStacks(boss, SPELL_FED, int32(_fed) - int32(DungeonKit::Stacks(boss, SPELL_FED)), boss,
                Tune::kFedMaxStacks);
    }

    void Feast(HakkarFight& fight, std::vector<Player*> const& open)
    {
        Creature* boss = fight.Hakkar();
        std::vector<Player*> marks = open.empty() ? LiveMarks(fight) : open;
        _gaze = 0;
        if (marks.empty())
            return;
        Player* victim = Acore::Containers::SelectRandomContainerElement(marks);
        fight.Say(TEXT_FEAST, victim);
        boss->CastSpell(victim, SPELL_FEAST, true);
        _fed = DungeonKit::AddStacks(boss, SPELL_FED, 1, boss, Tune::kFedMaxStacks);
        ++_feasts;
        fight.LogCycle("hm-feast", Acore::StringFormat("victim={} open={} fed={} feasts={}", victim->GetName(),
            open.size(), _fed, _feasts));
    }

    // ---- state (RB-1: one value per pull; nothing saved, RB-2) ----

    uint32 _mask = 0;
    uint32 _count = 0;
    uint32 _forced = 0;
    uint32 _drunk = 0;
    std::vector<HmBeatAt> _beats;
    uint32 _cycle = 0;
    uint32 _fired = 0;
    std::vector<Pending> _pending;

    uint32 _shriekEndAt = kNever;
    std::vector<Dive> _dives;
    bool _diving = false;
    std::map<uint64, VenomClock> _venom;
    std::set<uint32> _grownThisDrink;
    std::vector<Latch> _brood;
    std::vector<Wrap> _wraps;
    std::vector<OathMember> _oath;
    std::map<uint64, uint32> _lacerateAt;

    uint32 _markSpell = SPELL_MARK_HUNT;
    uint32 _markCount = Tune::kHuntMarks;
    std::vector<ObjectGuid> _marks;
    std::set<uint64> _everMarked;
    uint32 _passAt = kNever;
    uint32 _prowlerAt = kNever;
    std::vector<Prowler> _prowlers;
    DungeonKit::PowerMeter _meter;
    uint32 _gaze = 0;
    uint32 _fed = 0;

    // counters (the end line, `.dbtest zg hakkarhm state`)
    uint32 _shrieks = 0, _deafened = 0, _divesStarted = 0, _divesStruck = 0, _boiled = 0, _fumesGiven = 0,
        _venomGiven = 0, _grown = 0, _broodUp = 0, _wrapsMade = 0, _cutFree = 0, _overEdge = 0, _spiderPools = 0,
        _lacerates = 0, _oathsSworn = 0, _oathsKept = 0, _risen = 0, _marksGiven = 0, _prowlersUp = 0, _bursts = 0,
        _feasts = 0;
};

static hakkar_aspects* LiveAspects(WorldObject const* obj)
{
    InstanceScript* instance = obj ? ZulGurubKit::ZgInstance(obj) : nullptr;
    if (!instance)
        return nullptr;
    Creature* boss = ObjectAccessor::GetCreature(*obj, instance->GetGuidData(DATA_HAKKAR));
    if (!boss || !boss->IsAIEnabled)
        return nullptr;
    HakkarFight* fight = dynamic_cast<HakkarFight*>(boss->AI());
    return fight ? dynamic_cast<hakkar_aspects*>(fight->ActiveHardMode()) : nullptr;
}

void npc_zg_hakkar_cocoon::MovementInform(uint32 type, uint32 id)
{
    if (_carry.OnMovementInform(me, type, id))
        if (hakkar_aspects* hm = LiveAspects(me))
            hm->Notify(AddEvent::CocoonArrived, me);
}

void npc_zg_hakkar_cocoon::UpdateAI(uint32 diff)
{
    _carry.Update(me, diff, !LiveAspects(me));
}

void npc_zg_hakkar_cocoon::JustDied(Unit* /*killer*/)
{
    _carry.Release(me);
    if (hakkar_aspects* hm = LiveAspects(me))
        hm->Notify(AddEvent::CocoonOpened, me);
}

void npc_zg_hakkar_hm_add::JustDied(Unit* /*killer*/)
{
    hakkar_aspects* hm = LiveAspects(me);
    if (!hm)
        return;
    if (me->GetEntry() == NPC_DRAGGER)
        hm->Notify(AddEvent::DraggerDied, me);
    else if (me->GetEntry() == NPC_PROWLER)
        hm->Notify(AddEvent::ProwlerDied, me);
}

// ---- `.dbtest zg hakkarhm <subcommand>` -----------------------------------------------------------------------------

namespace
{
    struct LiveHm
    {
        HakkarFight* fight = nullptr;
        hakkar_aspects* hm = nullptr;
    };

    // The fighting Hakkar's Aspects, else an error and nothing.
    LiveHm FindLive(ChatHandler* handler)
    {
        LiveHm live;
        Creature* boss = ZgTest::FindBoss(handler, NPC_HAKKAR);
        if (!boss)
            return live;
        live.fight = boss->IsAIEnabled ? dynamic_cast<HakkarFight*>(boss->AI()) : nullptr;
        if (!live.fight)
        {
            handler->SendErrorMessage("hakkarhm: not on boss_hakkar_rework (wave 2 unbound?)");
            return live;
        }
        live.hm = dynamic_cast<hakkar_aspects*>(live.fight->ActiveHardMode());
        if (!live.hm)
            handler->SendErrorMessage("hakkarhm: no hard mode fight (`.dbtest zg aspects <1-5>` or `hardmode hakkar "
                "on` on heroic, then pull)");
        return live;
    }

    bool Fire(ChatHandler* handler, char const* what, char const* (hakkar_aspects::*fire)(HakkarFight&))
    {
        LiveHm live = FindLive(handler);
        if (!live.hm)
            return false;
        if (char const* refused = (live.hm->*fire)(*live.fight))
        {
            handler->SendErrorMessage("hakkarhm {}: {}", what, refused);
            return false;
        }
        handler->PSendSysMessage("hakkarhm {}: fired", what);
        return true;
    }

    bool HandleInfo(ChatHandler* handler)
    {
        InstanceScript* instance = ZgTest::GmInstance(handler);
        if (!instance)
            return false;
        uint32 const boss = kBossSlot;
        handler->PSendSysMessage("{}: boss {}, pull latch {}, kill slot {} {}; aspects {} ({}), ladder paid {}",
            kBossNames[kKillSlot], DungeonTest::StateName(ZulGurubKit::SlotState(instance, boss)),
            instance->GetData(PullArmedData(boss)), kKillSlot,
            DungeonTest::StateName(ZulGurubKit::SlotState(instance, kKillSlot)), ZulGurubKit::AspectCount(instance),
            MaskNames(ZulGurubKit::AspectMask(instance)), instance->GetData(DATA_HAKKAR_LADDER));
        return true;
    }

    bool HandleState(ChatHandler* handler)
    {
        LiveHm live = FindLive(handler);
        if (!live.hm)
            return false;
        handler->PSendSysMessage("hakkarhm: {}", live.hm->StateLine());
        return true;
    }

    bool HandleShriek(ChatHandler* handler) { return Fire(handler, "shriek", &hakkar_aspects::TestShriek); }
    bool HandleDive(ChatHandler* handler) { return Fire(handler, "dive", &hakkar_aspects::TestDive); }
    bool HandleWrap(ChatHandler* handler) { return Fire(handler, "wrap", &hakkar_aspects::TestWrap); }
    bool HandleBrood(ChatHandler* handler) { return Fire(handler, "brood", &hakkar_aspects::TestBrood); }
    bool HandleProwlers(ChatHandler* handler) { return Fire(handler, "prowlers", &hakkar_aspects::TestProwlers); }
    bool HandlePass(ChatHandler* handler) { return Fire(handler, "pass", &hakkar_aspects::TestPass); }

    bool HandleGaze(ChatHandler* handler, uint32 value)
    {
        LiveHm live = FindLive(handler);
        if (!live.hm)
            return false;
        if (char const* refused = live.hm->TestGaze(*live.fight, value))
        {
            handler->SendErrorMessage("hakkarhm gaze: {}", refused);
            return false;
        }
        handler->PSendSysMessage("hakkarhm gaze: {}", live.hm->StateLine());
        return true;
    }

    bool HandleLoa(ChatHandler* handler, uint32 loa)
    {
        LiveHm live = FindLive(handler);
        if (!live.hm)
            return false;
        if (char const* refused = live.hm->TestLoa(*live.fight, loa))
        {
            handler->SendErrorMessage("hakkarhm loa: {}", refused);
            return false;
        }
        handler->PSendSysMessage("hakkarhm loa: {} drunk, its course runs now", LoaName(loa));
        return true;
    }

    // The ladder the kill would pay now (no chest): the live fight's aspects and held count, else the instance's
    // aspects and the players on the map.
    bool HandleLadder(ChatHandler* handler)
    {
        InstanceScript* instance = ZgTest::GmInstance(handler);
        if (!instance)
            return false;
        uint32 aspects = ZulGurubKit::AspectCount(instance);
        uint32 held = 0;
        Creature* boss = ZgTest::FindBoss(handler, NPC_HAKKAR);
        HakkarFight* fight = boss && boss->IsAIEnabled ? dynamic_cast<HakkarFight*>(boss->AI()) : nullptr;
        if (hakkar_aspects* hm = fight ? dynamic_cast<hakkar_aspects*>(fight->ActiveHardMode()) : nullptr)
        {
            aspects = hm->Count();
            held = fight->Held();
        }
        else if (Player* gm = handler->GetPlayer())
            for (auto const& ref : gm->GetMap()->GetPlayers())
                if (Player* p = ref.GetSource())
                    if (!p->IsGameMaster())
                        ++held;
        Ladder const l = LadderFor(aspects, held);
        handler->PSendSysMessage("hakkarhm ladder: aspects {} held {} per10 {}: grab bags {}, heroic items {}, hard "
            "mode items {}, mounts {}, rows {}, title {}", l.aspects, held, l.perTen, l.grabBags, l.heroicItems,
            l.hardModeItems, l.mounts, LadderRows(l), l.title ? "Godslayer" : "-");
        return true;
    }

    ChatCommandTable const& HakkarHardModeTestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info", HandleInfo, SEC_GAMEMASTER, Console::No },
            { "state", HandleState, SEC_GAMEMASTER, Console::No },
            { "shriek", HandleShriek, SEC_GAMEMASTER, Console::No },
            { "dive", HandleDive, SEC_GAMEMASTER, Console::No },
            { "wrap", HandleWrap, SEC_GAMEMASTER, Console::No },
            { "brood", HandleBrood, SEC_GAMEMASTER, Console::No },
            { "prowlers", HandleProwlers, SEC_GAMEMASTER, Console::No },
            { "pass", HandlePass, SEC_GAMEMASTER, Console::No },
            { "gaze", HandleGaze, SEC_GAMEMASTER, Console::No },
            { "loa", HandleLoa, SEC_GAMEMASTER, Console::No },
            { "ladder", HandleLadder, SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_zg_hakkar_hard_mode()
{
    ZgHakkar::RegisterHakkarHardMode([](Creature* boss) { return std::make_unique<hakkar_aspects>(boss); },
        Tune::kHealthPerPlayer);
    RegisterDungeonReworkCreatureAI(npc_zg_hakkar_cocoon, ZulGurubRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_zg_hakkar_hm_add, ZulGurubRework::kInstanceScriptName);
    ZgTest::RegisterBoss(kKey, HakkarHardModeTestCommands());
}
