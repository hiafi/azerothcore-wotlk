/*
 * mod-dungeon-bosses, Zul'Gurub D3: High Priestess Mar'li (14510, boss_marli_rework), normal and heroic, on the raid
 * boss frame (DungeonKit::RaidBossAI: count, health per player, test knobs, pull / kill lines, the one end order).
 * Theme "Feeding the Brood" (ruling 62). Build spec: docs/dungeons/zul-gurub-rework.md lines 1027-1272, ML1-ML14 and
 * ML20; HANDOFF section 3.7.3, section 3.5 rules 1-40, section 7 #20 A, #26 A, Df-31. Numbers: MarliLogic.h. Data:
 * apps/dbc-tools source/npcs/zul_gurub/marli.py and the D3 rev (texts, the stock eggs made dressing). The hard mode
 * (D3H, Two bodies) fights on this AI through MarliFight.h.
 *
 * Replaces the stock boss_marli and npc_spawn_of_marli (src/server/scripts/EasternKingdoms/ZulGurub/boss_marli.cpp,
 * untouched; its spell_hatch_eggs, spell_enveloping_webs and spell_marli_transform stay registered, the last one
 * still swaps her weapons on the stock Spider Form 24084 this script casts). Re-implemented stock behavior (credit,
 * AGENTS.md): the troll / spider form swap on 24084 and 24085 with her stock yells 1, 2 and 4, Thrash 3391 on her
 * victim, the brood's "fully grown" emote. Charge, the threat wipe and the timed form swap are gone.
 *
 *   ML1  Avatar of Shadra    a wrap every 50 s from the pull: spider form, yell 1; she stays the spider while any
 *                            cocoon is whole and turns back (yell 4, a taunt swap event) when the last one opens
 *   ML2  Cocoon              1 per 5 players (at most one tank): a Silk Cocoon (Vehicle 531, 10,000) carries the player
 *   ML3  The brood feeds     1 s after the wrap 1 per 4 (H 1 per 3) Spawn hatch at the egg field's centroid, one more
 *                            each wrap, run to the cocoons, latch, drag them toward the field (walk; H run) and feed
 *                            5% (H 8%) a second; Full Grown after 20 s (H 15 s) fed: 15,000, double damage, +50%
 *                            speed, it turns on the raid. A taunt pulls one off for 6 s; roots and stuns hold it.
 *   ML4  Web Spray           as the spider, 1 lane per 10 (H 5) players, 8 by 40 yd, 30% speed, 40 s (H 60)
 *   ML5  Corrosive Poison    as the spider, on her tank every 8 s
 *   ML6  Poison Shock        as the spider, every 8 s: a 10 yd Spread on a random player, 25%
 *   ML7  Poison Bolt Volley  as a troll at cycle 10 s and 30 s: 20% and 15% over 10 s, Poison
 *   ML8  Drain Life, Enlarge as a troll: Drain at 15 s and 35 s (kick), Enlarge on a Spawn at 25 s and 45 s (kick,
 *                            purge)
 *   ML9  Egg carriers (H)    a wrapped player gains an egg each 2 s; 8 s after the cut out they hatch as Hatchlings
 *   ML10-ML12 (H)            25 s after each wrap: Webbers (pull a player to the nest and wrap them there), Bursters
 *                            (walk to the largest group and burst), Leapers (leap to players 10-40 yd away)
 *   ML13 The mother feeds (H) as the spider: 3 Corrosive stacks on her tank, then she feeds on a cocoon herself
 *   ML14 To the nest (H)     a cocoon dragged to the field is lost: the player dies, Full Grown Spawn hatch
 *   ML20 Hard enrage         6:30: the 17 field eggs hatch, +200% damage done
 *
 * Every firing logs one INFO line "zg marli <mechanic> ... hp=<pct>" (rule 40, LS Z62). `.dbtest zg marli <mech>`
 * fires one now; `.dbtest zg marli state` prints the fight.
 */

#include "BossMechanics.h"
#include "Chat.h"
#include "ChatCommand.h"
#include "Containers.h"
#include "Creature.h"
#include "CreatureAI.h"
#include "DungeonKit.h"
#include "DungeonKitRaid.h"
#include "DungeonKitRaidUnits.h"
#include "GameObject.h"
#include "InstanceScript.h"
#include "Log.h"
#include "Map.h"
#include "MarliFight.h"
#include "MarliLogic.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "PassiveAI.h"
#include "Player.h"
#include "Random.h"
#include "ScriptedCreature.h"
#include "SpellAuraEffects.h"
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
#include <cmath>
#include <list>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

using namespace Acore::ChatCommands;
using namespace ZgMarli;
using BossMechanics::MechanicHandle;

namespace
{
    // The raid's loot (WP L-1): max(1, floor(held / 5)) distinct items of this pool at OnKill, the Normal pool or the
    // Heroic pool (reference_loot_template; apps/dbc-tools/source/items/zul_gurub_loot.py).
    uint32 constexpr kLootListNormal = 1700906;
    uint32 constexpr kLootListHeroic = 1700907;

    Milliseconds Ms(uint32 ms)
    {
        return Milliseconds(ms);
    }

    // The cocoon and brood AIs' orders (DoAction / SetGUID ids).
    enum MarliActions : int32
    {
        ACTION_COCOON_SEAT      = 1,    // SetGUID(player): seat that player
        ACTION_COCOON_DRAG_WALK = 2,
        ACTION_COCOON_DRAG_RUN  = 3,
        ACTION_COCOON_PAUSE     = 4,
        ACTION_COCOON_RELEASE   = 5,    // eject, stop
        ACTION_BROOD_GROW       = 6,    // Full Grown now (a Spawn hatched at the nest, ML14)
    };

    // The cocoon AI's GetData ids (BR-ML: why its last seat was refused).
    enum MarliData : uint32
    {
        DATA_COCOON_SEAT_REFUSAL = 1,   // DungeonKit::SeatRefusal
        DATA_COCOON_SEAT_CAST    = 2,   // the ride spell's SpellCastResult
    };

    uint32 constexpr kSeekPoint = 1;
    uint32 constexpr kBurstPoint = 2;
    uint32 constexpr kLeapPoint = 3;
    uint32 constexpr kLeapStuckMs = 3000;
    float constexpr kLeapSpeedXY = 20.f;
    float constexpr kLeapSpeedZ = 8.f;
    float constexpr kGripSpeedXY = 25.f;
    float constexpr kGripSpeedZ = 6.f;
    uint32 constexpr kBroodCorpseMs = 10000;

    BossMechanics::Color constexpr kLaneColor = BossMechanics::Color::White;     // Df-24: webs white
    BossMechanics::Color constexpr kHitColor = BossMechanics::Color::Red;        // Df-24: the default

    // A unit that cannot move on its own now: rooted, stunned, feared, polymorphed or disoriented (ML3: holds it).
    bool IsHeld(Unit const* u)
    {
        return u && (u->HasUnitState(UNIT_STATE_ROOT | UNIT_STATE_STUNNED | UNIT_STATE_CONFUSED | UNIT_STATE_FLEEING)
            || u->HasAuraType(SPELL_AURA_MOD_ROOT));
    }

    bool IsTauntSpell(SpellInfo const* spell)
    {
        return spell && (spell->HasEffect(SPELL_EFFECT_ATTACK_ME) || spell->HasAura(SPELL_AURA_MOD_TAUNT));
    }

    bool IsWrapped(Unit const* u)
    {
        return u && (u->HasAura(SPELL_SILK_WRAP) || u->GetVehicle());
    }

    // The players' shared eligibility: players only, never a wrapped one (rule 14).
    BossMechanics::Eligibility FightEligibility()
    {
        BossMechanics::Eligibility e;
        e.excludeAuras = { SPELL_SILK_WRAP };
        e.playersOnly = true;
        return e;
    }

    Position FieldCenter()
    {
        return Position(ZulGurubRework::kMarliEggField.x, ZulGurubRework::kMarliEggField.y,
            ZulGurubRework::kMarliEggField.z);
    }

    // The hard mode registry (MarliFight.h).
    MarliHardModeFactory& HardModeFactory()
    {
        static MarliHardModeFactory factory;
        return factory;
    }

    MarliIdleHook& IdleHook()
    {
        static MarliIdleHook hook;
        return hook;
    }
}

namespace ZgMarli
{
    char const* KitName(Kit kit)
    {
        switch (kit)
        {
            case Kit::Wrap:
                return "wrap";
            case Kit::Brood:
                return "brood";
            case Kit::WebSpray:
                return "spray";
            case Kit::Corrosive:
                return "corrosive";
            case Kit::PoisonShock:
                return "shock";
            case Kit::Volley:
                return "volley";
            case Kit::DrainLife:
                return "drain";
            case Kit::Enlarge:
                return "enlarge";
            case Kit::MotherFeeds:
                return "mother";
            case Kit::MixedWave:
                return "wave";
            case Kit::HardEnrage:
                return "enrage";
        }
        return "?";
    }

    void RegisterMarliHardMode(MarliHardModeFactory factory)
    {
        HardModeFactory() = std::move(factory);
    }

    void RegisterMarliIdleHook(MarliIdleHook hook)
    {
        IdleHook() = std::move(hook);
    }

    bool HasMarliHardMode()
    {
        return static_cast<bool>(HardModeFactory());
    }

    std::unique_ptr<MarliHardMode> CreateMarliHardMode(Creature* boss)
    {
        return HardModeFactory() ? HardModeFactory()(boss) : nullptr;
    }
}

// =====================================================================================================================
// High Priestess Mar'li
// =====================================================================================================================

struct boss_marli_rework : public DungeonKit::RaidBossAI, public MarliFight
{
    explicit boss_marli_rework(Creature* creature) : RaidBossAI(creature, kSlot, MakeSpec()) { }

    static DungeonKit::RaidBossSpec MakeSpec()
    {
        DungeonKit::RaidBossSpec spec;
        spec.dungeon = ZulGurubRework::kLogDungeon;
        spec.key = kKey;
        spec.healthPerPlayer = Tune::kHealthPerPlayer;
        spec.heroicHealthPerPlayer = Tune::kHeroicHealthPerPlayer;
        // Rule 4: every player keeps none of these after the fight (the frame strips them map-wide at its end).
        spec.fightAuras = { SPELL_SILK_WRAP, SPELL_EGG_CARRIER, SPELL_CORROSIVE_POISON, SPELL_POISON_BOLT_VOLLEY,
            SPELL_BROOD_VENOM, SPELL_WEBBED, SPELL_DRAIN_LIFE, SPELL_FEEDING };
        return spec;
    }

    // Df-8, rule 32: the offering latched by the instance at this pull (heroic only; the frame ANDs it with heroic).
    bool IsHardModePull() const override
    {
        return ZulGurubKit::IsHardModePull(me, kSlot);
    }

    // =================================================================================================================
    // MarliFight (the hard mode's view, and the adds' links)
    // =================================================================================================================

    Creature* Marli() override { return me; }
    bool IsHeroicFight() const override { return Heroic(); }
    MarliHardMode* ActiveHardMode() override { return _hm.get(); }
    uint32 ElapsedMs() const override { return FightMs(); }
    uint32 HeldCount() const override { return Held(); }
    uint32 PerK(uint32 perK) const override { return Targets(perK); }
    KitSwitches& Switches() override { return _f.sw; }
    Position NestPoint() const override { return _f.nest; }
    void SetNestPoint(Position const& nest) override { _f.nest = nest; }

    std::vector<Player*> FightPlayers() override
    {
        std::vector<Player*> out;
        for (auto const& ref : me->GetMap()->GetPlayers())
        {
            Player* p = ref.GetSource();
            if (!p || !p->IsInWorld() || !p->IsAlive() || p->IsGameMaster() || IsWrapped(p))
                continue;
            if (me->GetExactDist2d(p) > Tune::kFightYd)
                continue;
            out.push_back(p);
        }
        return out;
    }

    void SetSpiderCaster(Creature* caster) override
    {
        _f.spiderCaster = caster ? caster->GetGUID() : ObjectGuid::Empty;
    }

    Creature* SpiderCaster() override
    {
        if (_f.spiderCaster.IsEmpty())
            return me;
        Creature* c = ObjectAccessor::GetCreature(*me, _f.spiderCaster);
        return c && c->IsAlive() ? c : me;
    }

    bool SpiderKitActive() const override
    {
        return _f.spider || _f.sw.spiderKitAlways;
    }

    bool FireNow(Kit kit, Player* forced) override
    {
        if (!InFight())
            return false;
        uint32 const now = FightMs();
        switch (kit)
        {
            case Kit::Wrap:
                return Wrap(now, "test");
            case Kit::Brood:
                return HatchBrood(BroodCount(Held(), std::max<uint32>(_f.wraps, 1), Heroic()), _f.nest, false,
                    "test") > 0;
            case Kit::WebSpray:
                return WebSpray();
            case Kit::Corrosive:
                return Corrosive(1);
            case Kit::PoisonShock:
                return PoisonShock(forced);
            case Kit::Volley:
                return Volley();
            case Kit::DrainLife:
                return DrainLife(forced);
            case Kit::Enlarge:
                return Enlarge();
            case Kit::MotherFeeds:
                return Heroic() && MotherFeeds(now);
            case Kit::MixedWave:
                return Heroic() && MixedWave();
            case Kit::HardEnrage:
                return HardEnrage();
        }
        return false;
    }

    uint32 WrapPlayers(std::vector<Player*> const& players, bool atNest) override
    {
        uint32 const now = FightMs();
        uint32 wrapped = 0;
        for (Player* p : players)
        {
            if (!p || !p->IsAlive() || IsWrapped(p))
                continue;
            Creature* cocoon = me->SummonCreature(NPC_SILK_COCOON, p->GetPosition(), TEMPSUMMON_MANUAL_DESPAWN);
            if (!cocoon)
                continue;
            ApplyAddHealth(cocoon, Tune::kCocoonHealth);
            if (cocoon->IsAIEnabled && cocoon->AI())
                cocoon->AI()->SetGUID(p->GetGUID(), ACTION_COCOON_SEAT);
            if (p->GetVehicleBase() != cocoon)
            {
                // BR-ML: the check that refused (SeatInVehicleWhy), and the ride spell's cast result.
                uint32 const why = cocoon->IsAIEnabled && cocoon->AI()
                    ? cocoon->AI()->GetData(DATA_COCOON_SEAT_REFUSAL) : uint32(DungeonKit::SeatRefusal::NoUnit);
                uint32 const cast = cocoon->IsAIEnabled && cocoon->AI()
                    ? cocoon->AI()->GetData(DATA_COCOON_SEAT_CAST) : uint32(SPELL_CAST_OK);
                Log("cocoon-refused", Acore::StringFormat("player={} why={} cast_result={} vehicle={} in_flight={} "
                    "teleporting={} casting={}", p->GetName(),
                    DungeonKit::SeatRefusalName(static_cast<DungeonKit::SeatRefusal>(why)), cast,
                    p->GetVehicle() ? 1 : 0, p->IsInFlight() ? 1 : 0, p->IsBeingTeleported() ? 1 : 0,
                    p->IsNonMeleeSpellCast(false) ? 1 : 0));
                ++_f.seatRefused;
                cocoon->DespawnOrUnsummon();
                continue;
            }
            me->CastSpell(p, SPELL_SILK_WRAP, true);
            Cocoon c;
            c.unit = cocoon->GetGUID();
            c.player = p->GetGUID();
            c.name = p->GetName();
            c.wrappedMs = now;
            c.atNest = atNest;
            _f.cocoons[c.unit] = c;
            ++_f.cocoonsMade;
            ++wrapped;
        }
        return wrapped;
    }

    uint32 HatchBrood(uint32 count, Position const& at, bool fullGrown, char const* why) override
    {
        uint32 made = 0;
        for (uint32 i = 0; i < count; ++i)
        {
            if (Creature* spawn = SummonBrood(NPC_SPAWN_OF_MARLI, Scatter(at, Tune::kBroodScatterYd),
                Tune::kSpawnHealth))
            {
                ++made;
                if (fullGrown && spawn->IsAIEnabled && spawn->AI())
                    spawn->AI()->DoAction(ACTION_BROOD_GROW);
            }
        }
        _f.hatched += made;
        LogCycle("brood", Acore::StringFormat("why={} count={} full_grown={} wrap={}", why, made, fullGrown ? 1 : 0,
            _f.wraps));
        return made;
    }

    std::vector<Creature*> Cocoons() override
    {
        std::vector<Creature*> out;
        for (auto const& [guid, c] : _f.cocoons)
            if (Creature* unit = ObjectAccessor::GetCreature(*me, guid))
                if (unit->IsAlive())
                    out.push_back(unit);
        return out;
    }

    Player* Passenger(Creature* cocoon) override
    {
        if (!cocoon)
            return nullptr;
        auto it = _f.cocoons.find(cocoon->GetGUID());
        if (it == _f.cocoons.end())
            return nullptr;
        Player* p = ObjectAccessor::GetPlayer(*me, it->second.player);
        return p && p->IsAlive() && p->GetVehicleBase() == cocoon ? p : nullptr;
    }

    void JoinFight(Creature* unit) override
    {
        if (!unit)
            return;
        DoZoneInCombat(unit);
        Mechanic::TrackUnit(me, unit);
    }

    void Track(MechanicHandle handle) override
    {
        if (handle)
            _f.handles.push_back(handle);
    }

    void TrackSummon(Creature* summon) override
    {
        if (summon)
            _f.tracked.push_back(summon->GetGUID());
    }

    void RefreshDescriptor() override
    {
        Describe();
    }

    void Say(uint8 group, WorldObject const* target) override
    {
        Talk(group, target);
    }

    void FightLog(char const* mechanic, std::string const& detail) override
    {
        LogCycle(mechanic, detail);
    }

    // =================================================================================================================
    // The adds' links (called by the cocoon and brood AIs on her map's thread)
    // =================================================================================================================

    // ML3: the closed cocoon a brood unit goes for (the fewest claims, then the nearest); empty when none.
    ObjectGuid ClaimCocoon(Creature* unit)
    {
        if (!unit || !InFight())
            return ObjectGuid::Empty;
        std::vector<CocoonSlot> slots;
        std::vector<ObjectGuid> guids;
        for (auto const& [guid, c] : _f.cocoons)
        {
            Creature* cocoon = ObjectAccessor::GetCreature(*me, guid);
            if (!cocoon || !cocoon->IsAlive() || !Passenger(cocoon))
                continue;
            CocoonSlot s;
            s.key = guid.GetRawValue();
            s.claimed = uint32(c.claimed.size());
            s.distYd = unit->GetExactDist2d(cocoon);
            slots.push_back(s);
            guids.push_back(guid);
        }
        std::optional<std::size_t> const pick = PickCocoon(slots);
        if (!pick)
            return ObjectGuid::Empty;
        _f.cocoons[guids[*pick]].claimed.insert(unit->GetGUID());
        return guids[*pick];
    }

    void Unclaim(ObjectGuid cocoon, ObjectGuid unit)
    {
        auto it = _f.cocoons.find(cocoon);
        if (it == _f.cocoons.end())
            return;
        it->second.claimed.erase(unit);
        it->second.latched.erase(unit);
    }

    void SetLatched(ObjectGuid cocoon, ObjectGuid unit, bool on)
    {
        auto it = _f.cocoons.find(cocoon);
        if (it == _f.cocoons.end())
            return;
        if (on)
        {
            it->second.latched.insert(unit);
            it->second.claimed.insert(unit);
            ++_f.latches;
            Log("latch", Acore::StringFormat("cocoon_of={} latched={}", it->second.name, it->second.latched.size()));
        }
        else
            it->second.latched.erase(unit);
    }

    bool CocoonClosed(ObjectGuid cocoon)
    {
        Creature* c = ObjectAccessor::GetCreature(*me, cocoon);
        return c && c->IsAlive() && _f.cocoons.count(cocoon) && Passenger(c);
    }

    bool AnyClosedCocoon()
    {
        for (auto const& [guid, c] : _f.cocoons)
            if (CocoonClosed(guid))
                return true;
        return false;
    }

    Player* PassengerOf(ObjectGuid cocoon)
    {
        return Passenger(ObjectAccessor::GetCreature(*me, cocoon));
    }

    // Rule 17: an add turning on the raid picks the assist tank first (a tank who is not her tank), else the nearest
    // player of the fight.
    Unit* AddTarget(Creature* add)
    {
        Player* nearest = nullptr;
        Player* assist = nullptr;
        Unit const* tank = me->GetVictim();
        for (Player* p : FightPlayers())
        {
            if (!nearest || add->GetExactDist(p) < add->GetExactDist(nearest))
                nearest = p;
            if (p != tank && IsTankLike(p) && (!assist || add->GetExactDist(p) < add->GetExactDist(assist)))
                assist = p;
        }
        return assist ? static_cast<Unit*>(assist) : static_cast<Unit*>(nearest);
    }

    void NoteFullGrown(Creature* spawn, uint32 fedMs)
    {
        ++_f.fullGrown;
        LogCycle("full-grown", Acore::StringFormat("fed_ms={} alive={}", fedMs, _f.brood.size()));
        if (spawn)
            spawn->AI()->Talk(EMOTE_FULL_GROWN);
    }

    void NoteTaunted(Creature* unit, Unit* taunter, bool wasLatched)
    {
        ++_f.taunts;
        Log("brood-taunted", Acore::StringFormat("entry={} by={} latched={}", unit->GetEntry(),
            taunter ? taunter->GetName() : std::string("-"), wasLatched ? 1 : 0));
    }

    // ML3 / ML14: the drag reached its point (the cocoon AI's MovementInform).
    void CocoonArrived(Creature* cocoon)
    {
        auto it = cocoon ? _f.cocoons.find(cocoon->GetGUID()) : _f.cocoons.end();
        if (it == _f.cocoons.end() || !InFight())
            return;
        Player* p = Passenger(cocoon);
        if (!Heroic() || !_f.sw.toTheNest || it->second.atNest || !p)
        {
            Log("cocoon-at-nest", Acore::StringFormat("player={} (no loss on normal)", it->second.name));
            return;
        }
        // ML14 (H): the player is given to the brood; Full Grown Spawn hatch at the field.
        Talk(EMOTE_TO_THE_NEST, p);
        ++_f.lostAtNest;
        std::string const name = it->second.name;
        ObjectGuid const guid = it->first;
        if (cocoon->IsAIEnabled && cocoon->AI())
            cocoon->AI()->DoAction(ACTION_COCOON_RELEASE);
        Unit::Kill(me, p);
        LogCycle("to-the-nest", Acore::StringFormat("player={}", name));
        CocoonGone(guid, "lost", false);
        cocoon->DespawnOrUnsummon();
        HatchBrood(NestBroodCount(Held()), _f.nest, true, "nest");
    }

    // ML10 (H): a Webber finished its wrap channel on `player`: a cocoon at the nest.
    void WebberWrapped(Creature* webber, Player* player)
    {
        if (!InFight() || !player || !player->IsAlive() || IsWrapped(player))
            return;
        uint32 const n = WrapPlayers({ player }, true);
        ++_f.webberWraps;
        LogCycle("webber-wrap", Acore::StringFormat("player={} webber={} cocoon={}", player->GetName(),
            webber ? webber->GetGUID().GetCounter() : 0, n));
    }

    // ML10 (H): the Webber's pull target: a player of the fight within 60 yd of it, never a tank (rule 25: the grip
    // walks a player up to 60 yd; tanks hold her and the brood), never one already wrapped or gripped.
    Player* WebPullTarget(Creature* webber)
    {
        std::vector<Player*> pool;
        for (Player* p : FightPlayers())
            if (!IsTankLike(p) && webber->GetExactDist2d(p) <= Tune::kWebPullRangeYd && !_f.gripped.count(p->GetGUID()))
                pool.push_back(p);
        if (pool.empty())
            return nullptr;
        Player* p = Acore::Containers::SelectRandomContainerElement(pool);
        _f.gripped.insert(p->GetGUID());
        return p;
    }

    void ReleaseGrip(ObjectGuid player)
    {
        _f.gripped.erase(player);
    }

    // ML12 (H): a player 10-40 yd from the Leaper, egg carriers on their way out first.
    Player* LeapTarget(Creature* leaper)
    {
        std::vector<LeapCandidate> candidates;
        std::vector<Player*> players = FightPlayers();
        for (Player* p : players)
        {
            LeapCandidate c;
            c.key = p->GetGUID().GetRawValue();
            c.distYd = leaper->GetExactDist2d(p);
            c.eggCarrier = p->HasAura(SPELL_EGG_CARRIER);
            candidates.push_back(c);
        }
        std::vector<uint64> const pool = LeapPool(candidates, Tune::kLeapMinYd, Tune::kLeapMaxYd);
        if (pool.empty())
            return nullptr;
        uint64 const key = Acore::Containers::SelectRandomContainerElement(pool);
        for (Player* p : players)
            if (p->GetGUID().GetRawValue() == key)
                return p;
        return nullptr;
    }

    // ML11 (H): the Burster's goal: the largest group of the fight.
    std::optional<Position> LargestGroupSpot()
    {
        std::vector<Player*> const players = FightPlayers();
        std::vector<Point2> points;
        for (Player const* p : players)
            points.push_back({ p->GetPositionX(), p->GetPositionY() });
        std::optional<std::size_t> const i = LargestGroup(points, Tune::kGroupRadiusYd);
        if (!i)
            return std::nullopt;
        return players[*i]->GetPosition();
    }

    void NoteBurst(Creature* burster, bool killed)
    {
        ++_f.bursts;
        LogCycle("burst", Acore::StringFormat("killed_on_way={} at=({:.1f},{:.1f})", killed ? 1 : 0,
            burster->GetPositionX(), burster->GetPositionY()));
    }

    void NoteLeap(Player* target, bool hit)
    {
        ++_f.leaps;
        Log("leap", Acore::StringFormat("target={} hit={}", target ? target->GetName() : std::string("-"),
            hit ? 1 : 0));
    }

    void NoteWebber(char const* what, Player* target)
    {
        Log(what, Acore::StringFormat("target={}", target ? target->GetName() : std::string("-")));
    }

    // A spell of hers was kicked or failed (rule 21: nothing she starts with a cast stays started).
    void OnSpellFailed(SpellInfo const* spell) override
    {
        if (spell && (spell->Id == SPELL_DRAIN_LIFE || spell->Id == SPELL_ENLARGE) && InFight())
        {
            ++_f.kicks;
            Log("kicked", Acore::StringFormat("spell={}", spell->Id == SPELL_DRAIN_LIFE ? "drain" : "enlarge"));
        }
        RaidBossAI::OnSpellFailed(spell);
    }

    void DamageTaken(Unit* attacker, uint32& damage, DamageEffectType type, SpellSchoolMask mask) override
    {
        if (_hm && InFight())
            _hm->OnDamageTaken(*this, attacker, damage, type);
        RaidBossAI::DamageTaken(attacker, damage, type, mask);
    }

    void SummonedCreatureDies(Creature* summon, Unit* killer) override
    {
        if (!summon || !InFight())
            return;
        ObjectGuid const guid = summon->GetGUID();
        switch (summon->GetEntry())
        {
            case NPC_SILK_COCOON:
                if (_f.cocoons.count(guid))
                {
                    ++_f.opened;
                    CocoonGone(guid, "opened", true);
                }
                break;
            case NPC_SPAWN_OF_MARLI:
            case NPC_HATCHLING:
                _f.brood.erase(guid);
                ++_f.broodKilled;
                break;
            case NPC_BROOD_BURSTER:
                CancelBursterZone(guid);
                break;
            default:
                break;
        }
        if (_hm)
            _hm->OnSummonDied(*this, summon, killer);
    }

    void PrintState(ChatHandler* handler)
    {
        if (!InFight())
        {
            handler->PSendSysMessage("Mar'li: not in a fight.");
            return;
        }
        uint32 const now = FightMs();
        handler->PSendSysMessage("Mar'li: {} s, {}, wraps {}, next wrap in {} s, next troll beat {} in {} s, "
            "enraged {}, hard mode {}.", now / 1000, _f.spider ? "spider" : "troll", _f.wraps,
            _f.nextWrapMs > now ? (_f.nextWrapMs - now) / 1000 : 0, TrollBeatName(_f.nextTroll.beat),
            _f.nextTroll.atMs > now ? (_f.nextTroll.atMs - now) / 1000 : 0, _f.enraged ? 1 : 0, _hm ? 1 : 0);
        handler->PSendSysMessage("Mar'li: cocoons {} (closed {}), brood {}, mother {}; {}", _f.cocoons.size(),
            ClosedCount(), _f.brood.size(), _f.motherFeeding ? "feeding" : "-", Summary());
        for (auto const& [guid, c] : _f.cocoons)
            handler->PSendSysMessage("  cocoon of {}: {} s, latched {}, claimed {}, {}{}", c.name,
                (now - c.wrappedMs) / 1000, c.latched.size(), c.claimed.size(), c.dragging ? "dragging" : "still",
                c.atNest ? ", at the nest" : "");
    }

protected:
    // =================================================================================================================
    // The frame's hooks
    // =================================================================================================================

    uint32 HealthPerPlayer() const override
    {
        // The hard mode object is made here: the frame reads the health after HardMode() is set and before OnPull.
        uint32 const base = RaidBossAI::HealthPerPlayer();
        if (!HardMode())
            return base;
        if (!_hm)
        {
            _hm = CreateMarliHardMode(me);
            if (!_hm)
                LOG_WARN(DungeonKit::kLogCategory, "zg marli hard mode pull with no D3H factory registered: the plain "
                    "heroic runs");
        }
        return _hm ? _hm->HealthPerPlayer(base) : base;
    }

    std::string PullDetail() const override
    {
        return Acore::StringFormat("cocoons={} brood={} lanes={}", CocoonCount(Held()),
            BroodCount(Held(), 1, Heroic()), LaneCount(Held(), Heroic()));
    }

    std::string KillDetail() const override
    {
        return Summary();
    }

    void OnKill(Unit* /*killer*/) override
    {
        // Her body is the unit that dies last on the hard mode too (the Avatar shares her bar, D3H): the frame's kill.
        AddLoot(Heroic() ? kLootListHeroic : kLootListNormal);  // rule 1: the one allowed loot add
    }

    void OnReset() override
    {
        RestoreForm();
        ResetEggs();
        _f = Fight();
        _hm.reset();
    }

    void OnPull(Unit* /*who*/) override
    {
        // The object HealthPerPlayer made for this pull (none unless it is a hard mode pull).
        std::unique_ptr<MarliHardMode> hm = HardMode() ? std::move(_hm) : nullptr;
        _f = Fight();
        _hm = std::move(hm);
        _f.nest = FieldCenter();
        _f.nextWrapMs = Tune::kWrapFirstMs;
        _f.nextTroll = NextTrollBeat(0);
        _f.nextThrashMs = urand(4000, 6000);
        Talk(SAY_AGGRO);
        Mechanic::SetPhase(me, kPhaseTroll);
        Describe();
        if (_hm)
        {
            _hm->OnEngage(*this);
            Log("hard-mode", "D3H engaged");
        }
    }

    void OnFightEnd(DungeonKit::Raid::FightEnd why) override
    {
        if (_hm)
        {
            _hm->OnEnd(*this, why == DungeonKit::Raid::FightEnd::Kill);
            _hm.reset();
        }
        // Every cocoon lets its player go before the frame despawns it (rule 4: no seat outlives the fight).
        for (auto const& [guid, c] : _f.cocoons)
            if (Creature* cocoon = ObjectAccessor::GetCreature(*me, guid))
                if (cocoon->IsAIEnabled && cocoon->AI())
                    cocoon->AI()->DoAction(ACTION_COCOON_RELEASE);
        for (MechanicHandle h : _f.handles)
            if (h)
                Mechanic::Cancel(me, h);
        for (auto const& [guid, h] : _f.bursterZones)
            if (h)
                Mechanic::Cancel(me, h);
        for (EggRelease const& e : _f.eggs)
            if (e.runOut)
                Mechanic::Cancel(me, e.runOut);
        for (ObjectGuid const& g : _f.tracked)
            if (Creature* c = ObjectAccessor::GetCreature(*me, g))
                c->DespawnOrUnsummon();
        RestoreForm();
        ResetEggs();
        Log("summary", Acore::StringFormat("end={} {}", DungeonKit::Raid::FightEndName(why), Summary()));
        if (why == DungeonKit::Raid::FightEnd::Kill)
            Talk(SAY_DEATH);
        _f = Fight();
    }

    void UpdateIdle(uint32 /*diff*/) override
    {
        if (IdleHook() && me->IsAlive() && !me->IsInEvadeMode())
            IdleHook()(me);
    }

    bool ZoneSummon(Creature* summon) const override
    {
        // The cocoon is a vehicle the raid opens; it never fights.
        return summon->GetEntry() != NPC_SILK_COCOON;
    }

    void OnSummoned(Creature* summon) override
    {
        // The instance hands every Spawn of Mar'li to her AI too (stock): a summon of hers arrives twice.
        if (!_f.seen.insert(summon->GetGUID()).second)
            return;
        switch (summon->GetEntry())
        {
            case NPC_SPAWN_OF_MARLI:
            case NPC_HATCHLING:
                _f.brood.insert(summon->GetGUID());
                Mechanic::TrackUnit(me, summon);
                break;
            case NPC_BROOD_WEBBER:
            case NPC_BROOD_LEAPER:
                Mechanic::TrackUnit(me, summon);
                break;
            case NPC_BROOD_BURSTER:
                Mechanic::TrackUnit(me, summon);
                AddBursterZone(summon);
                break;
            default:
                break;
        }
        if (_hm)
            _hm->OnSummoned(*this, summon);
    }

    void OnSummonDespawned(Creature* summon) override
    {
        ObjectGuid const guid = summon->GetGUID();
        _f.brood.erase(guid);
        CancelBursterZone(guid);
        if (_f.cocoons.count(guid))
            CocoonGone(guid, "despawned", false);
    }

    void OnBeat() override
    {
        if (_hm)
            _hm->OnBeat(*this);
        Position const spawn(ZulGurubRework::kMarliSpawn.x, ZulGurubRework::kMarliSpawn.y,
            ZulGurubRework::kMarliSpawn.z);
        if (me->GetExactDist2d(spawn) > Tune::kLeashYd)
        {
            Log("leash", Acore::StringFormat("dist={:.1f}", me->GetExactDist2d(spawn)));
            EnterEvadeMode(EVADE_REASON_BOUNDARY);
        }
    }

    void UpdateFight(uint32 diff) override
    {
        if (_hm)
            _hm->OnUpdate(*this, diff);
        if (!InFight())
            return;
        uint32 const now = FightMs();
        UpdateCycle(now);
        UpdateMother(now, diff);
        _f.dragMs += diff;
        if (_f.dragMs >= Tune::kDragTickMs)
        {
            _f.dragMs = 0;
            UpdateCocoons(now);
        }
        UpdateEggReleases(now);
        if (me->HasUnitState(UNIT_STATE_CASTING) || _f.motherFeeding)
            return;
        if (now >= _f.nextThrashMs)
        {
            _f.nextThrashMs = now + urand(10000, 20000);
            DoCastVictim(SPELL_THRASH);
        }
        DoMeleeAttackIfReady();
    }

private:
    // =================================================================================================================
    // State: one container, reset at the pull, at the fight's end and on a reset (rule 4)
    // =================================================================================================================

    struct Cocoon
    {
        ObjectGuid unit;
        ObjectGuid player;
        std::string name;
        uint32 wrappedMs = 0;
        uint32 eggs = 0;
        bool atNest = false;
        bool dragging = false;
        Position dragTo;        // the nest point the running carry heads for
        GuidSet claimed;
        GuidSet latched;
    };

    struct EggRelease
    {
        ObjectGuid player;
        std::string name;
        uint32 eggs = 0;
        uint32 hatchAtMs = 0;
        MechanicHandle runOut;
    };

    struct Fight
    {
        KitSwitches sw;
        Position nest;
        ObjectGuid spiderCaster;
        bool spider = false;
        uint32 wraps = 0;
        uint32 nextWrapMs = 0;
        uint32 broodAtMs = 0;
        uint32 broodCount = 0;
        TrollBeatAt nextTroll;
        uint32 nextCorrosiveMs = 0;
        uint32 nextShockMs = 0;
        uint32 sprayAtMs = 0;
        uint32 motherAtMs = 0;
        uint32 waveAtMs = 0;
        uint32 nextThrashMs = 0;
        uint32 dragMs = 0;
        bool enraged = false;
        std::map<ObjectGuid, Cocoon> cocoons;
        GuidSet brood;
        GuidSet seen;
        GuidSet gripped;
        std::vector<EggRelease> eggs;
        std::map<ObjectGuid, MechanicHandle> bursterZones;
        std::vector<MechanicHandle> handles;
        std::vector<ObjectGuid> tracked;
        // ML13 (H)
        bool motherFeeding = false;
        ObjectGuid motherCocoon;
        uint32 motherSinceMs = 0;
        uint32 motherTickMs = 0;
        // counters (the summary line)
        uint32 cocoonsMade = 0;
        uint32 opened = 0;
        uint32 diedInside = 0;
        uint32 lostAtNest = 0;
        uint32 hatched = 0;
        uint32 broodKilled = 0;
        uint32 latches = 0;
        uint32 fullGrown = 0;
        uint32 taunts = 0;
        uint32 lanes = 0;
        uint32 shocks = 0;
        uint32 corrosive = 0;
        uint32 volleys = 0;
        uint32 drains = 0;
        uint32 enlarges = 0;
        uint32 kicks = 0;
        uint32 skipped = 0;
        uint32 hatchlings = 0;
        uint32 waves = 0;
        uint32 webberWraps = 0;
        uint32 bursts = 0;
        uint32 leaps = 0;
        uint32 mothers = 0;
        uint32 seatRefused = 0;     // BR-ML: cocoons whose seat refused (the wrap backfills the next candidate)
    };

    Fight _f;
    // Mutable: made in HealthPerPlayer (a const hook the frame calls at the pull).
    mutable std::unique_ptr<MarliHardMode> _hm;

    std::string Summary() const
    {
        return Acore::StringFormat("wraps={} cocoons={} opened={} died_inside={} lost={} hatched={} brood_killed={} "
            "latches={} full_grown={} taunts={} lanes={} shocks={} corrosive={} volleys={} drains={} enlarges={} "
            "kicks={} skipped={} hatchlings={} waves={} webber_wraps={} bursts={} leaps={} mothers={} enraged={} "
            "seat_refused={}",
            _f.wraps, _f.cocoonsMade, _f.opened, _f.diedInside, _f.lostAtNest, _f.hatched, _f.broodKilled, _f.latches,
            _f.fullGrown, _f.taunts, _f.lanes, _f.shocks, _f.corrosive, _f.volleys, _f.drains, _f.enlarges, _f.kicks,
            _f.skipped, _f.hatchlings, _f.waves, _f.webberWraps, _f.bursts, _f.leaps, _f.mothers, _f.enraged ? 1 : 0,
            _f.seatRefused);
    }

    uint32 ClosedCount()
    {
        uint32 n = 0;
        for (auto const& [guid, c] : _f.cocoons)
            if (CocoonClosed(guid))
                ++n;
        return n;
    }

    // A tank: her victim, or a player the role provider names a tank (playerbots: the bot's role; humans: the spec).
    bool IsTankLike(Player const* p) const
    {
        return p && (p == me->GetVictim()
            || BossMechanics::GetRoleProvider().Get(nullptr, p) == BossMechanics::Role::Tank);
    }

    // A floor spot within `radius` of `at` (the map's height there; `at` when none is found).
    Position Scatter(Position const& at, float radius) const
    {
        float const angle = frand(0.f, 2.f * float(M_PI));
        float const dist = frand(0.f, radius);
        float const x = at.GetPositionX() + dist * std::cos(angle);
        float const y = at.GetPositionY() + dist * std::sin(angle);
        float z = me->GetMapHeight(x, y, at.GetPositionZ() + 5.f);
        if (z <= INVALID_HEIGHT)
            z = at.GetPositionZ();
        return Position(x, y, z, angle);
    }

    Creature* SummonBrood(uint32 entry, Position const& at, uint32 health)
    {
        Creature* unit = me->SummonCreature(entry, at, TEMPSUMMON_CORPSE_TIMED_DESPAWN, kBroodCorpseMs);
        if (!unit)
            return nullptr;
        ApplyAddHealth(unit, health);
        unit->CastSpell(unit, SPELL_HATCH, true);
        return unit;
    }

    void RestoreForm()
    {
        me->RemoveAurasDueToSpell(SPELL_SPIDER_FORM);
        me->RemoveAurasDueToSpell(SPELL_BROOD_WAKES);
        me->SetReactState(REACT_AGGRESSIVE);
    }

    // Section 7 #20 A: the stock eggs are dressing; the enrage opens the field's, the end closes every one near her.
    // Every egg around her, the whole field included wherever she is tanked (R-PRI-A n2: the search reaches past the
    // field's far edge).
    std::list<GameObject*> Eggs() const
    {
        std::list<GameObject*> eggs;
        float const field = me->GetExactDist2d(ZulGurubRework::kMarliEggField.x, ZulGurubRework::kMarliEggField.y);
        me->GetGameObjectListWithEntryInGrid(eggs, GO_SPIDER_EGG,
            std::max(Tune::kEggSearchYd, field + Tune::kFieldEggYd + 5.f));
        return eggs;
    }

    void ResetEggs()
    {
        for (GameObject* egg : Eggs())
            if (egg->GetGoState() != GO_STATE_READY)
                egg->SetGoState(GO_STATE_READY);
    }

    void Describe()
    {
        BossMechanics::Descriptor d;
        // ML8 her kicks; ML10 (H) the Webber's
        d.interrupts.emplace_back(NPC_MARLI_ENTRY, SPELL_DRAIN_LIFE, 3);
        d.interrupts.emplace_back(NPC_MARLI_ENTRY, SPELL_ENLARGE, 2);
        d.purges.emplace_back(NPC_SPAWN_OF_MARLI, SPELL_ENLARGE, 2);
        // ML7 poison removal is a reward; Brood Venom (H) too
        d.dispels.emplace_back(SPELL_POISON_BOLT_VOLLEY, 1);
        // The kill order (SPEC Bots): her own cocoon (H), a feeding Spawn, cocoons, other Spawn, then her.
        if (!_f.motherCocoon.IsEmpty() && _f.motherFeeding)
            d.targets.push_back(BossMechanics::TargetEntry::ForUnit(_f.motherCocoon.GetRawValue(), 6));
        d.targets.emplace_back(NPC_SPAWN_OF_MARLI, 5, BossMechanics::Who::Dps,
            BossMechanics::Condition::HasAura(SPELL_LATCHED));
        d.targets.emplace_back(NPC_SILK_COCOON, 4);
        d.targets.emplace_back(NPC_SPAWN_OF_MARLI, 2);
        // The brood pickup: the off tank meets the brood (the taunt swap entry keeps it off her until her form
        // changes).
        d.targets.emplace_back(NPC_SPAWN_OF_MARLI, 2, BossMechanics::Who::AssistTank);
        if (Heroic())
        {
            d.interrupts.emplace_back(NPC_BROOD_WEBBER, SPELL_WEB_PULL, 3);
            d.interrupts.emplace_back(NPC_BROOD_WEBBER, SPELL_WEBBER_WRAP, 3);
            d.dispels.emplace_back(SPELL_BROOD_VENOM, 1);
            d.targets.emplace_back(NPC_HATCHLING, 5, BossMechanics::Who::Dps,
                BossMechanics::Condition::HasAura(SPELL_LATCHED));
            d.targets.emplace_back(NPC_BROOD_WEBBER, 4);
            d.targets.emplace_back(NPC_BROOD_BURSTER, 4, BossMechanics::Who::Ranged);
            d.targets.emplace_back(NPC_BROOD_LEAPER, 3);
            d.targets.emplace_back(NPC_HATCHLING, 2);
            d.targets.emplace_back(NPC_HATCHLING, 2, BossMechanics::Who::AssistTank);
        }
        // ML5: the swap on her form change only (Mechanic::TauntSwapNow at the turn back); 0 = events only.
        d.tauntSwaps.emplace_back(NPC_MARLI_ENTRY, SPELL_CORROSIVE_POISON, 0);
        if (_hm)
            _hm->ConfigureDescriptor(*this, d);
        Mechanic::Describe(me, std::move(d));
    }

    static uint32 constexpr NPC_MARLI_ENTRY = kEntry;

    // =================================================================================================================
    // The cycle (ML1) and the kit
    // =================================================================================================================

    void UpdateCycle(uint32 now)
    {
        if (_f.sw.wraps && now >= _f.nextWrapMs)
        {
            _f.nextWrapMs += Tune::kWrapEveryMs;
            Wrap(now, "grid");
        }
        if (_f.broodAtMs && now >= _f.broodAtMs)
        {
            _f.broodAtMs = 0;
            Talk(SAY_SPIDER_SPAWN);
            HatchBrood(_f.broodCount, _f.nest, false, "wrap");
        }

        if (SpiderKitActive())
        {
            if (_f.sw.spiderKitAlways && !_f.nextCorrosiveMs && !_f.nextShockMs)
            {
                _f.nextCorrosiveMs = now + Tune::kCorrosiveFirstMs;
                _f.nextShockMs = now + Tune::kShockFirstMs;
            }
            if (_f.nextCorrosiveMs && now >= _f.nextCorrosiveMs)
            {
                _f.nextCorrosiveMs += Tune::kCorrosiveEveryMs;
                // ML13: while she feeds she has left her tank.
                if (_f.sw.corrosive && !_f.motherFeeding)
                    Corrosive(1);
            }
            if (_f.nextShockMs && now >= _f.nextShockMs)
            {
                _f.nextShockMs += Tune::kShockEveryMs;
                if (_f.sw.poisonShock)
                    PoisonShock(nullptr);
            }
            if (_f.sprayAtMs && now >= _f.sprayAtMs)
            {
                _f.sprayAtMs = 0;
                if (_f.sw.webSpray)
                    WebSpray();
            }
            if (_f.motherAtMs && now >= _f.motherAtMs)
            {
                _f.motherAtMs = 0;
                if (Heroic() && _f.sw.motherFeeds)
                    MotherFeeds(now);
            }
        }
        if (_f.waveAtMs && now >= _f.waveAtMs)
        {
            _f.waveAtMs = 0;
            if (Heroic() && _f.sw.mixedWave)
                MixedWave();
        }

        if (now >= _f.nextTroll.atMs)
        {
            TrollBeatAt const beat = _f.nextTroll;
            _f.nextTroll = NextTrollBeat(beat.atMs);
            if (_f.spider && !_f.sw.trollKitAlways)
            {
                ++_f.skipped;
                Log("troll-beat-skipped", Acore::StringFormat("beat={} (spider form)", TrollBeatName(beat.beat)));
            }
            else
                FireTrollBeat(beat.beat);
        }

        if (!_f.enraged && now >= _f.sw.hardEnrageMs)
            HardEnrage();
    }

    void FireTrollBeat(TrollBeat beat)
    {
        switch (beat)
        {
            case TrollBeat::Volley:
                if (_f.sw.volley)
                    Volley();
                break;
            case TrollBeat::Drain:
                DrainLife(nullptr);
                break;
            case TrollBeat::Enlarge:
                Enlarge();
                break;
        }
    }

    // ML1 / ML2: the wrap. Spider form (yell 1), 1 per 5 players of the fight in cocoons (at most one tank), the brood
    // 1 s later, the spider beats from now.
    bool Wrap(uint32 now, char const* why)
    {
        ++_f.wraps;
        std::vector<Player*> const players = FightPlayers();
        std::vector<WrapCandidate> candidates;
        for (Player* p : players)
            candidates.push_back({ p->GetGUID().GetRawValue(), IsTankLike(p) });
        std::vector<std::size_t> order(candidates.size());
        for (std::size_t i = 0; i < order.size(); ++i)
            order[i] = i;
        Acore::Containers::RandomShuffle(order);
        // BR-ML: the whole shuffled order (still at most one tank); a refused seat falls to the next candidate until
        // CocoonCount are wrapped or the list runs out (WrapBackfill).
        uint32 const want = CocoonCount(Held());
        std::vector<uint64> const keys = PickWrapTargets(candidates, order, uint32(candidates.size()));
        std::vector<Player*> ordered;
        for (uint64 key : keys)
            for (Player* p : players)
                if (p->GetGUID().GetRawValue() == key)
                    ordered.push_back(p);

        // "Shadra, make of me your avatar!" only when she becomes it (not on the hard mode: R-PRI-A n3).
        if (_f.sw.priestessTransforms)
            Talk(SAY_TRANSFORM);
        if (_f.sw.priestessTransforms && !me->HasAura(SPELL_SPIDER_FORM))
            DoCastSelf(SPELL_SPIDER_FORM, true);
        _f.spider = true;
        Mechanic::SetPhase(me, kPhaseSpider);

        std::vector<Player*> picked;
        uint32 wrapped = 0;
        uint32 tried = 0;
        for (Player* p : ordered)
        {
            if (!WrapBackfillWants(want, wrapped, tried))
                break;
            ++tried;
            picked.push_back(p);
            wrapped += WrapPlayers({ p }, false);
        }
        uint32 const refused = tried - wrapped;
        for (Player* p : picked)
            if (IsWrapped(p))
                Talk(EMOTE_WRAP, p);

        _f.broodAtMs = now + Tune::kBroodAfterWrapMs;
        _f.broodCount = BroodCount(Held(), _f.wraps, Heroic());
        if (!_f.nextCorrosiveMs)
            _f.nextCorrosiveMs = now + Tune::kCorrosiveFirstMs;
        if (!_f.nextShockMs)
            _f.nextShockMs = now + Tune::kShockFirstMs;
        _f.sprayAtMs = now + Tune::kSprayAfterWrapMs;
        if (Heroic())
        {
            _f.motherAtMs = now + Tune::kMotherAfterWrapMs;
            _f.waveAtMs = now + Tune::kMixedWaveAfterWrapMs;
        }
        std::string names;
        for (Player* p : picked)
            names += (names.empty() ? "" : ",") + std::string(p->GetName());
        LogCycle("wrap", Acore::StringFormat("why={} n={} wrapped={} of={} candidates={} refused={} brood_next={} "
            "players={}", why, _f.wraps, wrapped, want, players.size(), refused, _f.broodCount,
            names.empty() ? "-" : names));
        if (_hm)
            _hm->OnWrap(*this, picked);
        return wrapped > 0;
    }

    // ML1: the last cocoon is gone: back to troll (yell 4) and the taunt swap event (ML5).
    void TurnBack(char const* why)
    {
        _f.spider = false;
        if (!_f.sw.spiderKitAlways)
        {
            _f.nextCorrosiveMs = 0;
            _f.nextShockMs = 0;
            _f.sprayAtMs = 0;
            _f.motherAtMs = 0;
        }
        EndMother("turned back");
        if (_f.sw.priestessTransforms && me->HasAura(SPELL_SPIDER_FORM))
        {
            me->RemoveAurasDueToSpell(SPELL_SPIDER_FORM);
            DoCastSelf(SPELL_TRANSFORM_BACK, true);
            Talk(SAY_TRANSFORM_BACK);
        }
        Mechanic::SetPhase(me, kPhaseTroll);
        bool const swap = Mechanic::TauntSwapNow(me, SpiderCaster());
        LogCycle("troll", Acore::StringFormat("why={} swap_event={}", why, swap ? 1 : 0));
    }

    // ML5: Corrosive Poison on the spider caster's victim (`stacks` casts).
    bool Corrosive(uint32 stacks)
    {
        Creature* caster = SpiderCaster();
        Unit* tank = caster ? caster->GetVictim() : nullptr;
        if (!tank)
            return false;
        for (uint32 i = 0; i < stacks; ++i)
            caster->CastSpell(tank, SPELL_CORROSIVE_POISON, true);
        ++_f.corrosive;
        Aura const* aura = tank->GetAura(SPELL_CORROSIVE_POISON);
        Log("corrosive", Acore::StringFormat("tank={} stacks={}", tank->GetName(), aura ? aura->GetStackAmount() : 0));
        return true;
    }

    // ML6: a 10 yd Spread on a random player of the fight (the tank included, rule 13).
    bool PoisonShock(Player* forced)
    {
        Player* target = forced;
        if (!target)
        {
            std::vector<Player*> const players = FightPlayers();
            if (players.empty())
                return false;
            target = Acore::Containers::SelectRandomContainerElement(players);
        }
        GuidSet carriers;
        carriers.insert(target->GetGUID());
        MechanicHandle const h = Mechanic::Spread(me, Tune::kShockRadiusYd, Ms(Tune::kShockWarnMs))
            .Targets(carriers).Damage(Tune::kShockPct).TankDamage(Tune::kShockPct).School(SPELL_SCHOOL_NATURE)
            .Spell(SPELL_POISON_SHOCK).Eligible(FightEligibility()).Color(kHitColor).Tag(TAG_POISON_SHOCK);
        Track(h);
        ++_f.shocks;
        Log("shock", Acore::StringFormat("target={} handle={}", target->GetName(), h.id));
        return h.IsValid();
    }

    // ML4: lanes from the spider caster toward random players of the fight, players slowed to 30% inside.
    bool WebSpray()
    {
        Creature* caster = SpiderCaster();
        if (!caster)
            return false;
        uint32 const count = LaneCount(Held(), Heroic());
        std::vector<Player*> players = FightPlayers();
        Acore::Containers::RandomShuffle(players);
        uint32 const lasts = Heroic() ? Tune::kHeroicSprayLastsMs : Tune::kSprayLastsMs;
        Position const origin = caster->GetPosition();
        caster->CastSpell(caster, SPELL_WEB_SPRAY, true);
        uint32 made = 0;
        for (uint32 i = 0; i < count; ++i)
        {
            float const facing = i < players.size() ? caster->GetAbsoluteAngle(players[i]->GetPosition())
                : frand(0.f, 2.f * float(M_PI));
            MechanicHandle const h = Mechanic::Line(me, origin, facing, Tune::kSprayLengthYd, Tune::kSprayWidthYd,
                Ms(Tune::kSprayWarnMs)).Persistent(Ms(lasts), Ms(Tune::kSprayTickMs)).Rider(SPELL_WEBBED)
                .Eligible(FightEligibility()).Color(kLaneColor).Tag(TAG_WEB_SPRAY);
            if (h)
            {
                Track(h);
                ++made;
            }
        }
        _f.lanes += made;
        LogCycle("web-spray", Acore::StringFormat("lanes={} of={} lasts_s={}", made, count, lasts / 1000));
        return made > 0;
    }

    // ML7: the Volley on everyone of the fight (spell_zg_marli_fight_only).
    bool Volley()
    {
        me->CastSpell(me, SPELL_POISON_BOLT_VOLLEY, true);
        ++_f.volleys;
        LogCycle("volley");
        return true;
    }

    // ML8: Drain Life, a 7 s channel on a random player of the fight within 30 yd (kick).
    bool DrainLife(Player* forced)
    {
        if (me->HasUnitState(UNIT_STATE_CASTING) || _f.motherFeeding)
        {
            ++_f.skipped;
            Log("drain-skipped", "busy");
            return false;
        }
        Player* target = forced;
        if (!target)
        {
            std::vector<Player*> pool;
            for (Player* p : FightPlayers())
                if (me->GetExactDist(p) <= Tune::kDrainRangeYd)
                    pool.push_back(p);
            if (pool.empty())
                return false;
            target = Acore::Containers::SelectRandomContainerElement(pool);
        }
        DoCast(target, SPELL_DRAIN_LIFE);
        ++_f.drains;
        LogCycle("drain", Acore::StringFormat("target={}", target->GetName()));
        return true;
    }

    // ML8: Enlarge, a 2 s cast on a living Spawn without it (kick, or purge the buff).
    bool Enlarge()
    {
        if (me->HasUnitState(UNIT_STATE_CASTING) || _f.motherFeeding)
        {
            ++_f.skipped;
            return false;
        }
        std::vector<Creature*> pool;
        for (ObjectGuid const& g : _f.brood)
            if (Creature* s = ObjectAccessor::GetCreature(*me, g))
                if (s->IsAlive() && s->GetEntry() == NPC_SPAWN_OF_MARLI && !s->HasAura(SPELL_ENLARGE)
                    && me->GetExactDist(s) <= Tune::kVolleyRangeYd)
                    pool.push_back(s);
        if (pool.empty())
        {
            Log("enlarge-skipped", "no Spawn alive");
            return false;
        }
        Creature* target = Acore::Containers::SelectRandomContainerElement(pool);
        DoCast(target, SPELL_ENLARGE);
        ++_f.enlarges;
        Log("enlarge", Acore::StringFormat("spawn={}", target->GetGUID().GetCounter()));
        return true;
    }

    // ML20: the field's eggs hatch (section 7 #20 A: the stock eggs within 30 yd of the centroid) and +200% damage.
    bool HardEnrage()
    {
        if (_f.enraged)
            return false;
        _f.enraged = true;
        Talk(EMOTE_BROOD_WAKES);
        DoCastSelf(SPELL_BROOD_WAKES, true);
        Position const center = FieldCenter();
        uint32 hatched = 0;
        for (GameObject* egg : Eggs())
        {
            if (egg->GetExactDist2d(center) > Tune::kFieldEggYd || egg->GetGoState() != GO_STATE_READY)
                continue;
            egg->SetGoState(GO_STATE_ACTIVE);
            if (SummonBrood(NPC_SPAWN_OF_MARLI, egg->GetPosition(), Tune::kSpawnHealth))
                ++hatched;
        }
        if (!hatched)
            hatched = HatchBrood(Tune::kFieldEggFallback, center, false, "enrage-fallback");
        else
            _f.hatched += hatched;
        LogCycle("hard-enrage", Acore::StringFormat("field_hatched={} damage_pct={}", hatched,
            Tune::kEnrageDamagePct));
        return true;
    }

    // ML10-ML12 (H): 25 s after a wrap the field sends Webbers, Bursters and Leapers (flat health, counts scale).
    bool MixedWave()
    {
        WaveCounts const w = ZgMarli::MixedWave(Held());
        Talk(EMOTE_MIXED_WAVE);
        uint32 made = 0;
        if (_f.sw.webbers)
            for (uint32 i = 0; i < w.webbers; ++i)
                made += SummonBrood(NPC_BROOD_WEBBER, Scatter(_f.nest, Tune::kBroodScatterYd), Tune::kWebberHealth)
                    ? 1 : 0;
        for (uint32 i = 0; i < w.bursters; ++i)
            made += SummonBrood(NPC_BROOD_BURSTER, Scatter(_f.nest, Tune::kBroodScatterYd), Tune::kBursterHealth)
                ? 1 : 0;
        for (uint32 i = 0; i < w.leapers; ++i)
            made += SummonBrood(NPC_BROOD_LEAPER, Scatter(_f.nest, Tune::kBroodScatterYd), Tune::kLeaperHealth)
                ? 1 : 0;
        ++_f.waves;
        LogCycle("mixed-wave", Acore::StringFormat("webbers={} bursters={} leapers={} made={}",
            _f.sw.webbers ? w.webbers : 0, w.bursters, w.leapers, made));
        return made > 0;
    }

    // ML13 (H): she bites her tank for three Corrosive stacks, leaves it and feeds on a cocoon herself (no taunt moves
    // her; REACT_PASSIVE), until that cocoon opens or its player dies.
    bool MotherFeeds(uint32 now)
    {
        if (_f.motherFeeding || SpiderCaster() != me)
            return false;
        std::vector<Creature*> pool;
        for (Creature* c : Cocoons())
            if (Passenger(c))
                pool.push_back(c);
        if (pool.empty())
            return false;
        Creature* cocoon = Acore::Containers::SelectRandomContainerElement(pool);
        Player* p = Passenger(cocoon);
        Corrosive(Tune::kMotherBiteStacks);
        Talk(EMOTE_MOTHER_FEEDS, p);
        me->InterruptNonMeleeSpells(false);
        me->SetReactState(REACT_PASSIVE);
        me->AttackStop();
        me->GetMotionMaster()->Clear(false);
        me->GetMotionMaster()->MoveFollow(cocoon, 1.5f, 0.f);
        _f.motherFeeding = true;
        _f.motherCocoon = cocoon->GetGUID();
        _f.motherSinceMs = now;
        _f.motherTickMs = 0;
        ++_f.mothers;
        Describe();
        LogCycle("mother-feeds", Acore::StringFormat("player={}", p ? p->GetName() : std::string("-")));
        return true;
    }

    void UpdateMother(uint32 now, uint32 diff)
    {
        if (!_f.motherFeeding)
            return;
        Creature* cocoon = ObjectAccessor::GetCreature(*me, _f.motherCocoon);
        Player* p = Passenger(cocoon);
        if (!p)
        {
            EndMother("cocoon opened");
            return;
        }
        if (now - _f.motherSinceMs > Tune::kMotherMaxMs)
        {
            EndMother("timeout");
            return;
        }
        _f.motherTickMs += diff;
        if (_f.motherTickMs < Tune::kFeedTickMs)
            return;
        _f.motherTickMs = 0;
        if (me->GetExactDist2d(cocoon) > Tune::kMotherFeedYd)
            return;
        me->CastSpell(p, SPELL_MOTHER_FEED, true);
        me->CastCustomSpell(SPELL_MOTHER_FEED_HEAL, SPELLVALUE_BASE_POINT0,
            int32(PctOfMax(me->GetMaxHealth(), Tune::kMotherHealBasisPoints)), me, true);
    }

    void EndMother(char const* why)
    {
        if (!_f.motherFeeding)
            return;
        _f.motherFeeding = false;
        _f.motherCocoon.Clear();
        me->SetReactState(REACT_AGGRESSIVE);
        me->GetMotionMaster()->Clear(false);
        if (Unit* victim = me->SelectVictim())
            AttackStart(victim);
        Describe();
        LogCycle("mother-ends", Acore::StringFormat("why={}", why));
    }

    // =================================================================================================================
    // Cocoons: deaths inside, the drag, eggs (every 250 ms)
    // =================================================================================================================

    void UpdateCocoons(uint32 now)
    {
        std::vector<ObjectGuid> guids;
        for (auto const& [guid, c] : _f.cocoons)
            guids.push_back(guid);
        for (ObjectGuid const& guid : guids)
        {
            auto it = _f.cocoons.find(guid);
            if (it == _f.cocoons.end())
                continue;
            Cocoon& c = it->second;
            Creature* cocoon = ObjectAccessor::GetCreature(*me, guid);
            if (!cocoon || !cocoon->IsAlive())
            {
                CocoonGone(guid, "gone", false);
                continue;
            }
            Player* p = ObjectAccessor::GetPlayer(*me, c.player);
            if (!p || !p->IsAlive() || p->GetVehicleBase() != cocoon)
            {
                bool const died = !p || !p->IsAlive();
                if (died)
                    ++_f.diedInside;
                if (cocoon->IsAIEnabled && cocoon->AI())
                    cocoon->AI()->DoAction(ACTION_COCOON_RELEASE);
                CocoonGone(guid, died ? "player died" : "player left", false);
                cocoon->DespawnOrUnsummon();
                continue;
            }
            // ML9 (H): an egg each 2 s inside (rule 31: the stack count reasserted on change).
            if (Heroic() && _f.sw.eggCarriers)
            {
                uint32 const eggs = EggsFor(now - c.wrappedMs);
                if (eggs && eggs != c.eggs)
                {
                    c.eggs = eggs;
                    Aura* aura = p->GetAura(SPELL_EGG_CARRIER);
                    if (!aura)
                        aura = me->AddAura(SPELL_EGG_CARRIER, p);
                    if (aura)
                        aura->SetStackAmount(uint8(eggs));
                }
            }
            if (c.atNest)
                continue;
            // ML3: the drag runs while a free latched unit is on it, at the fastest one's speed ratio.
            std::vector<float> ratios;
            for (ObjectGuid const& g : c.latched)
                if (Creature* u = ObjectAccessor::GetCreature(*me, g))
                    if (u->IsAlive() && !IsHeld(u))
                        ratios.push_back(u->GetSpeedRate(MOVE_RUN) / Tune::kBroodRunRate);
            bool const run = Heroic() && _f.sw.toTheNest;
            float const rate = DragRate(run ? Tune::kDragRunRate : Tune::kDragWalkRate, ratios);
            if (rate > 0.f)
            {
                cocoon->SetSpeed(run ? MOVE_RUN : MOVE_WALK, rate);
                // A carry in flight when the nest point moves (the hard mode's 40% walk) re-paths to the new one
                // (R-PRI-A m1).
                if (c.dragging && c.dragTo.GetExactDist2d(_f.nest) > 1.f)
                    c.dragging = false;
                if (!c.dragging && cocoon->IsAIEnabled && cocoon->AI())
                {
                    c.dragging = true;
                    c.dragTo = _f.nest;
                    cocoon->AI()->DoAction(run ? ACTION_COCOON_DRAG_RUN : ACTION_COCOON_DRAG_WALK);
                }
            }
            else if (c.dragging && cocoon->IsAIEnabled && cocoon->AI())
            {
                c.dragging = false;
                cocoon->AI()->DoAction(ACTION_COCOON_PAUSE);
            }
        }
        if (_f.spider && !_f.sw.spiderKitAlways && !AnyClosedCocoon())
            TurnBack("last cocoon");
    }

    // A cocoon is no longer whole: the player is out (`released`: cut out alive by the raid), its brood looks again.
    void CocoonGone(ObjectGuid guid, char const* why, bool released)
    {
        auto it = _f.cocoons.find(guid);
        if (it == _f.cocoons.end())
            return;
        Cocoon const c = it->second;
        _f.cocoons.erase(it);
        Player* p = ObjectAccessor::GetPlayer(*me, c.player);
        if (p)
            p->RemoveAurasDueToSpell(SPELL_SILK_WRAP);
        _f.gripped.erase(c.player);
        uint32 const eggs = p && p->HasAura(SPELL_EGG_CARRIER) ? c.eggs : 0;
        if (released && p && p->IsAlive() && eggs && Heroic())
            ReleaseEggs(p, eggs);
        else if (p)
            p->RemoveAurasDueToSpell(SPELL_EGG_CARRIER);
        if (_f.motherFeeding && _f.motherCocoon == guid)
            EndMother(why);
        LogCycle("cocoon-gone", Acore::StringFormat("player={} why={} inside_s={} eggs={} latched={}", c.name, why,
            (FightMs() - c.wrappedMs) / 1000, eggs, c.latched.size()));
    }

    // ML9 (H): the freed carrier runs out to the off tank (a RunOut, the drop spot by the off tank) before the eggs
    // hatch 8 s later where the carrier stands.
    void ReleaseEggs(Player* p, uint32 eggs)
    {
        EggRelease e;
        e.player = p->GetGUID();
        e.name = p->GetName();
        e.eggs = eggs;
        e.hatchAtMs = FightMs() + Tune::kEggHatchMs;
        BossMechanics::DropSpotRule rule;
        rule.Room(me->GetPosition(), Tune::kFightYd);
        BossMechanics::DropSpotRule::Circle near;
        near.center = OffTankSpot();
        near.radius = 5.f;
        rule.prefer.push_back(near);
        e.runOut = Mechanic::RunOut(me, p, Tune::kEggRunOutYd, Ms(Tune::kEggHatchMs)).DropSpot(rule)
            .Eligible(FightEligibility()).Color(kHitColor).Tag(TAG_EGG_CARRIER);
        _f.eggs.push_back(e);
        Log("eggs-carried", Acore::StringFormat("player={} eggs={}", e.name, eggs));
    }

    void UpdateEggReleases(uint32 now)
    {
        for (auto it = _f.eggs.begin(); it != _f.eggs.end();)
        {
            if (now < it->hatchAtMs)
            {
                ++it;
                continue;
            }
            Player* p = ObjectAccessor::GetPlayer(*me, it->player);
            uint32 made = 0;
            if (p)
            {
                p->RemoveAurasDueToSpell(SPELL_EGG_CARRIER);
                for (uint32 i = 0; i < it->eggs; ++i)
                    made += SummonBrood(NPC_HATCHLING, Scatter(p->GetPosition(), 2.f), Tune::kHatchlingHealth) ? 1 : 0;
            }
            _f.hatchlings += made;
            LogCycle("eggs-hatch", Acore::StringFormat("player={} hatchlings={}", it->name, made));
            it = _f.eggs.erase(it);
        }
    }

    // Where the off tank holds the brood: a tank of the fight who is not her tank, else 20 yd from her toward the
    // nest.
    Position OffTankSpot()
    {
        Unit const* tank = me->GetVictim();
        for (Player* p : FightPlayers())
            if (p != tank && IsTankLike(p))
                return p->GetPosition();
        float const angle = me->GetAbsoluteAngle(_f.nest);
        Position spot(me->GetPositionX() + 20.f * std::cos(angle), me->GetPositionY() + 20.f * std::sin(angle),
            me->GetPositionZ());
        float const z = me->GetMapHeight(spot.GetPositionX(), spot.GetPositionY(), spot.GetPositionZ() + 5.f);
        if (z > INVALID_HEIGHT)
            spot.m_positionZ = z;
        return spot;
    }

    void AddBursterZone(Creature* burster)
    {
        MechanicHandle const h = Mechanic::Circle(me, burster, Tune::kBurstYd, Ms(1000))
            .Persistent(Ms(Tune::kBursterZoneMs), Ms(Tune::kBursterZoneMs)).Eligible(FightEligibility())
            .Color(kHitColor).Tag(TAG_BURSTER);
        if (h)
            _f.bursterZones[burster->GetGUID()] = h;
    }

    void CancelBursterZone(ObjectGuid burster)
    {
        auto it = _f.bursterZones.find(burster);
        if (it == _f.bursterZones.end())
            return;
        if (it->second)
            Mechanic::Cancel(me, it->second);
        _f.bursterZones.erase(it);
    }
};

namespace
{
    boss_marli_rework* MarliOf(Creature* any)
    {
        InstanceScript* instance = any ? any->GetInstanceScript() : nullptr;
        Creature* marli = instance ? instance->GetCreature(kSlot) : nullptr;
        if (!marli || !marli->IsAIEnabled || !marli->AI())
            return nullptr;
        return dynamic_cast<boss_marli_rework*>(marli->AI());
    }

    boss_marli_rework* FightingMarli(Creature* any)
    {
        boss_marli_rework* ai = MarliOf(any);
        return ai && ai->InFight() ? ai : nullptr;
    }
}

// =====================================================================================================================
// Silk Cocoon (301420): the vehicle. Never fights (NullCreatureAI: passive, no evade). Carries its player along the
// drag (DungeonKit::CarryVehicle, the Val'kyr pattern, ruling 68); every way out ejects (death, release, the dead-man
// switch when her fight is gone).
// =====================================================================================================================

struct npc_marli_cocoon_rework : public NullCreatureAI
{
    explicit npc_marli_cocoon_rework(Creature* creature) : NullCreatureAI(creature) { }

    void SetGUID(ObjectGuid const& guid, int32 id) override
    {
        if (id != ACTION_COCOON_SEAT)
            return;
        // A missing player is seated as nothing: LastRefusal says NoUnit.
        _carry.Seat(me, ObjectAccessor::GetPlayer(*me, guid), kCocoonSeat);
    }

    uint32 GetData(uint32 id) const override
    {
        switch (id)
        {
            case DATA_COCOON_SEAT_REFUSAL:
                return uint32(_carry.LastRefusal());
            case DATA_COCOON_SEAT_CAST:
                return _carry.LastCastResult();
            default:
                return 0;
        }
    }

    void DoAction(int32 action) override
    {
        switch (action)
        {
            case ACTION_COCOON_DRAG_WALK:
            case ACTION_COCOON_DRAG_RUN:
                if (boss_marli_rework* ai = FightingMarli(me))
                    _carry.Start(me, { ai->NestPoint() }, action == ACTION_COCOON_DRAG_RUN);
                break;
            case ACTION_COCOON_PAUSE:
                // An empty path: CarryVehicle stops sending legs (no stall resend) and the passenger stays.
                _carry.Start(me, {}, false);
                me->GetMotionMaster()->Clear(false);
                me->StopMoving();
                break;
            case ACTION_COCOON_RELEASE:
                _carry.Release(me);
                break;
            default:
                break;
        }
    }

    void MovementInform(uint32 type, uint32 id) override
    {
        if (_carry.OnMovementInform(me, type, id))
            if (boss_marli_rework* ai = FightingMarli(me))
                ai->CocoonArrived(me);
    }

    void UpdateAI(uint32 diff) override
    {
        _carry.Update(me, diff, !FightingMarli(me));
    }

    void JustDied(Unit* /*killer*/) override
    {
        _carry.Release(me);
    }

private:
    DungeonKit::CarryVehicle _carry;
};

// =====================================================================================================================
// The brood: Spawn of Mar'li (15041) and the Hatchling (301421, heroic). Passive while it has a job: it runs to the
// cocoon she assigns, latches, rides beside it and feeds on the player inside each second (unless held), growing; a
// Spawn is Full Grown after 20 s (H 15 s) fed and turns on the raid. A taunt pulls it off for 6 s. With no closed
// cocoon it fights the raid until one closes again. Hatchlings feed but never grow (designer question).
// =====================================================================================================================

struct npc_marli_brood_rework : public ScriptedAI
{
    enum class State : uint8
    {
        Seek,
        Latched,
        Taunted,
        Free,
        FullGrown,
    };

    explicit npc_marli_brood_rework(Creature* creature) : ScriptedAI(creature) { }

    void InitializeAI() override
    {
        ScriptedAI::InitializeAI();
        me->SetReactState(REACT_PASSIVE);
        me->SetObjectScale(Tune::kSpawnScale);
    }

    void Reset() override
    {
        if (_state != State::FullGrown && _state != State::Free)
            me->SetReactState(REACT_PASSIVE);
    }

    void MoveInLineOfSight(Unit* /*who*/) override { }

    void AttackStart(Unit* who) override
    {
        if (_state == State::Taunted || _state == State::Free || _state == State::FullGrown)
            ScriptedAI::AttackStart(who);
    }

    void DoAction(int32 action) override
    {
        if (action == ACTION_BROOD_GROW && me->GetEntry() == NPC_SPAWN_OF_MARLI)
            GrowUp();
    }

    void SpellHit(Unit* caster, SpellInfo const* spell) override
    {
        if (!IsTauntSpell(spell) || !caster || _state == State::Free || _state == State::FullGrown)
            return;
        bool const wasLatched = _state == State::Latched;
        Detach();
        _state = State::Taunted;
        _tauntMs = Tune::kTauntHoldMs;
        me->SetReactState(REACT_AGGRESSIVE);
        ScriptedAI::AttackStart(caster);
        if (boss_marli_rework* ai = FightingMarli(me))
            ai->NoteTaunted(me, caster, wasLatched);
    }

    void JustDied(Unit* /*killer*/) override
    {
        Detach();
    }

    void UpdateAI(uint32 diff) override
    {
        boss_marli_rework* ai = FightingMarli(me);
        if (!ai)
        {
            if (UpdateVictim())
                DoMeleeAttackIfReady();
            return;
        }
        _tickMs += diff;
        switch (_state)
        {
            case State::Seek:
                if (_tickMs >= Tune::kSeekRepathMs)
                {
                    _tickMs = 0;
                    Seek(ai);
                }
                break;
            case State::Latched:
                if (_tickMs >= Tune::kFeedTickMs)
                {
                    _tickMs = 0;
                    Feed(ai);
                }
                break;
            case State::Taunted:
                if (_tauntMs <= diff)
                {
                    _tauntMs = 0;
                    me->AttackStop();
                    me->SetReactState(REACT_PASSIVE);
                    _state = State::Seek;
                    _tickMs = Tune::kSeekRepathMs;
                    break;
                }
                _tauntMs -= diff;
                if (UpdateVictim())
                    DoMeleeAttackIfReady();
                break;
            case State::Free:
                if (_tickMs >= Tune::kFeedTickMs)
                {
                    _tickMs = 0;
                    if (ai->AnyClosedCocoon())
                    {
                        me->AttackStop();
                        me->SetReactState(REACT_PASSIVE);
                        _state = State::Seek;
                        break;
                    }
                }
                if (UpdateVictim())
                    DoMeleeAttackIfReady();
                break;
            case State::FullGrown:
                if (UpdateVictim())
                    DoMeleeAttackIfReady();
                break;
        }
    }

private:
    bool Hatchling() const
    {
        return me->GetEntry() == NPC_HATCHLING;
    }

    void Seek(boss_marli_rework* ai)
    {
        if (_cocoon.IsEmpty() || !ai->CocoonClosed(_cocoon))
        {
            if (!_cocoon.IsEmpty())
                ai->Unclaim(_cocoon, me->GetGUID());
            _cocoon = ai->ClaimCocoon(me);
            if (_cocoon.IsEmpty())
            {
                BecomeFree(ai);
                return;
            }
        }
        Creature* cocoon = ObjectAccessor::GetCreature(*me, _cocoon);
        if (!cocoon)
            return;
        if (me->GetExactDist2d(cocoon) <= Tune::kLatchYd)
        {
            Latch(ai, cocoon);
            return;
        }
        if (!IsHeld(me))
            me->GetMotionMaster()->MovePoint(kSeekPoint, cocoon->GetPosition(), FORCED_MOVEMENT_RUN);
    }

    void Latch(boss_marli_rework* ai, Creature* cocoon)
    {
        _state = State::Latched;
        _tickMs = 0;
        ai->SetLatched(_cocoon, me->GetGUID(), true);
        me->GetMotionMaster()->Clear(false);
        me->GetMotionMaster()->MoveFollow(cocoon, Tune::kFollowYd, frand(0.f, 2.f * float(M_PI)), MOTION_SLOT_ACTIVE,
            false, false);
        me->CastSpell(me, SPELL_LATCHED, true);
        if (Player* p = ai->PassengerOf(_cocoon))
            me->CastSpell(p, SPELL_FEEDING, true);
    }

    void Feed(boss_marli_rework* ai)
    {
        if (!ai->CocoonClosed(_cocoon))
        {
            Detach();
            _state = State::Seek;
            _tickMs = Tune::kSeekRepathMs;
            return;
        }
        if (IsHeld(me))
            return;
        Player* p = ai->PassengerOf(_cocoon);
        if (!p)
            return;
        if (!me->GetCurrentSpell(CURRENT_CHANNELED_SPELL))
            me->CastSpell(p, SPELL_FEEDING, true);
        me->CastSpell(p, SPELL_FEED, true);
        _fedMs += Tune::kFeedTickMs;
        if (Hatchling())
            return;
        me->SetObjectScale(FeedScale(_fedMs, ai->IsHeroicFight()));
        if (IsFullGrown(_fedMs, ai->IsHeroicFight()))
            GrowUp();
    }

    void Detach()
    {
        if (_cocoon.IsEmpty())
            return;
        if (boss_marli_rework* ai = MarliOf(me))
            ai->Unclaim(_cocoon, me->GetGUID());
        _cocoon.Clear();
        me->RemoveAurasDueToSpell(SPELL_LATCHED);
        me->InterruptNonMeleeSpells(false);
        if (me->IsAlive())
            me->GetMotionMaster()->Clear(false);
    }

    void BecomeFree(boss_marli_rework* ai)
    {
        _state = State::Free;
        me->SetReactState(REACT_AGGRESSIVE);
        if (Unit* target = ai->AddTarget(me))
            ScriptedAI::AttackStart(target);
    }

    // ML3: full health again and three times as much, double damage, half again as fast; it turns on the raid.
    void GrowUp()
    {
        Detach();
        _state = State::FullGrown;
        boss_marli_rework* ai = MarliOf(me);
        if (ai)
            ai->ApplyAddHealth(me, Tune::kFullGrownHealth);
        me->SetFullHealth();
        me->SetObjectScale(Tune::kFullGrownScale);
        me->CastSpell(me, SPELL_FULL_GROWN, true);
        me->SetReactState(REACT_AGGRESSIVE);
        if (ai)
        {
            ai->NoteFullGrown(me, _fedMs);
            if (Unit* target = ai->AddTarget(me))
                ScriptedAI::AttackStart(target);
        }
    }

    State _state = State::Seek;
    ObjectGuid _cocoon;
    uint32 _fedMs = 0;
    uint32 _tickMs = 0;
    uint32 _tauntMs = 0;
};

// =====================================================================================================================
// Brood Webber (301422, heroic): stays at the nest; Web Pull (2 s cast, kick) grips a random player of the fight to
// it, then Wrap (5 s channel, kick or kill it) makes a cocoon at the nest. Never melees.
// =====================================================================================================================

struct npc_marli_webber_rework : public ScriptedAI
{
    explicit npc_marli_webber_rework(Creature* creature) : ScriptedAI(creature) { }

    void Reset() override
    {
        me->SetReactState(REACT_PASSIVE);
        _pullMs = Tune::kWebPullFirstMs;
        Clear();
    }

    void MoveInLineOfSight(Unit* /*who*/) override { }
    void AttackStart(Unit* /*who*/) override { }

    void UpdateAI(uint32 diff) override
    {
        boss_marli_rework* ai = FightingMarli(me);
        if (!ai || !me->IsAlive())
            return;
        if (_wrapInMs)
        {
            if (_wrapInMs <= diff)
            {
                _wrapInMs = 0;
                StartWrap(ai);
            }
            else
                _wrapInMs -= diff;
        }
        if (_busy)
        {
            _busyMs += diff;
            // Rule 21: a pull or wrap that ended with neither callback (the target died, released, left) is dropped.
            if (!me->HasUnitState(UNIT_STATE_CASTING) && !_wrapInMs && _busyMs >= Tune::kWebberStuckMs)
            {
                ai->NoteWebber("webber-stuck", Target());
                Clear();
            }
            return;
        }
        if (me->HasUnitState(UNIT_STATE_CASTING) || !ai->Switches().webbers)
            return;
        if (_pullMs > diff)
        {
            _pullMs -= diff;
            return;
        }
        _pullMs = Tune::kWebPullEveryMs;
        Player* target = ai->WebPullTarget(me);
        if (!target)
            return;
        _target = target->GetGUID();
        _busy = true;
        _busyMs = 0;
        me->SetFacingToObject(target);
        DoCast(target, SPELL_WEB_PULL);
        ai->NoteWebber("web-pull", target);
    }

    void OnSpellCast(SpellInfo const* spell) override
    {
        if (!spell || spell->Id != SPELL_WEB_PULL)
            return;
        Player* p = Target();
        if (!p || !p->IsAlive() || IsWrapped(p))
        {
            Clear();
            return;
        }
        Position const dest = me->GetNearPosition(Tune::kWebPullLandYd, 0.f);
        DungeonKit::JumpTo(p, dest, kGripSpeedXY, kGripSpeedZ);
        _wrapInMs = Tune::kWebberWrapDelayMs;
    }

    void OnSpellFailed(SpellInfo const* spell) override
    {
        if (!spell || (spell->Id != SPELL_WEB_PULL && spell->Id != SPELL_WEBBER_WRAP))
            return;
        if (boss_marli_rework* ai = MarliOf(me))
            ai->NoteWebber(spell->Id == SPELL_WEB_PULL ? "web-pull-kicked" : "webber-wrap-kicked", Target());
        Clear();
    }

    void OnChannelFinished(SpellInfo const* spell) override
    {
        if (!spell || spell->Id != SPELL_WEBBER_WRAP)
            return;
        if (boss_marli_rework* ai = FightingMarli(me))
            ai->WebberWrapped(me, Target());
        Clear();
    }

    void JustDied(Unit* /*killer*/) override
    {
        Clear();
    }

private:
    Player* Target()
    {
        return _target.IsEmpty() ? nullptr : ObjectAccessor::GetPlayer(*me, _target);
    }

    void StartWrap(boss_marli_rework* ai)
    {
        Player* p = Target();
        if (!p || !p->IsAlive() || IsWrapped(p) || me->GetExactDist(p) > Tune::kWebPullLandYd + 8.f)
        {
            ai->NoteWebber("webber-wrap-missed", p);
            Clear();
            return;
        }
        DoCast(p, SPELL_WEBBER_WRAP);
    }

    void Clear()
    {
        if (!_target.IsEmpty())
            if (boss_marli_rework* ai = MarliOf(me))
                ai->ReleaseGrip(_target);
        _target.Clear();
        _busy = false;
        _busyMs = 0;
        _wrapInMs = 0;
    }

    ObjectGuid _target;
    uint32 _pullMs = 0;
    uint32 _wrapInMs = 0;
    uint32 _busyMs = 0;
    bool _busy = false;
};

// =====================================================================================================================
// Brood Burster (301423, heroic): no threat list; walks at half a player's speed (its template) to the largest group
// of the fight and bursts there (8 yd, 30%, Brood Venom); killed on the way it bursts for 4 yd. A registry Circle rides
// it (boss_marli_rework::AddBursterZone) so bots keep clear.
// =====================================================================================================================

struct npc_marli_burster_rework : public ScriptedAI
{
    explicit npc_marli_burster_rework(Creature* creature) : ScriptedAI(creature) { }

    void Reset() override
    {
        me->SetReactState(REACT_PASSIVE);
        _retargetMs = 0;
        _burst = false;
        _goal.reset();
    }

    void MoveInLineOfSight(Unit* /*who*/) override { }
    void AttackStart(Unit* /*who*/) override { }

    void DamageTaken(Unit* /*attacker*/, uint32& damage, DamageEffectType /*type*/, SpellSchoolMask /*mask*/) override
    {
        if (_burst || damage < me->GetHealth())
            return;
        _burst = true;
        me->CastSpell(me, SPELL_BURST_SMALL, true);
        if (boss_marli_rework* ai = FightingMarli(me))
            ai->NoteBurst(me, true);
    }

    void UpdateAI(uint32 diff) override
    {
        boss_marli_rework* ai = FightingMarli(me);
        if (!ai || _burst || !me->IsAlive())
            return;
        // Arrived: any player of the fight within reach, or the goal reached.
        for (Player* p : ai->FightPlayers())
            if (me->GetExactDist2d(p) <= Tune::kBurstArriveYd)
            {
                Burst(ai);
                return;
            }
        if (_goal && me->GetExactDist2d(*_goal) <= Tune::kBurstArriveYd)
        {
            Burst(ai);
            return;
        }
        if (_retargetMs > diff)
        {
            _retargetMs -= diff;
            return;
        }
        _retargetMs = Tune::kBursterRetargetMs;
        _goal = ai->LargestGroupSpot();
        if (_goal && !IsHeld(me))
            me->GetMotionMaster()->MovePoint(kBurstPoint, *_goal, FORCED_MOVEMENT_RUN);
    }

private:
    void Burst(boss_marli_rework* ai)
    {
        _burst = true;
        me->CastSpell(me, SPELL_BURST, true);
        ai->NoteBurst(me, false);
        me->KillSelf();
    }

    std::optional<Position> _goal;
    uint32 _retargetMs = 0;
    bool _burst = false;
};

// =====================================================================================================================
// Brood Leaper (301424, heroic): no threat list, cannot be tanked; every 6 s it leaps to a random player 10-40 yd
// away (egg carriers first): 15% and Brood Venom. A root holds it.
// =====================================================================================================================

struct npc_marli_leaper_rework : public ScriptedAI
{
    explicit npc_marli_leaper_rework(Creature* creature) : ScriptedAI(creature) { }

    void Reset() override
    {
        me->SetReactState(REACT_PASSIVE);
        _leapMs = Tune::kLeapEveryMs / 2;
        _jumpMs = 0;
        _target.Clear();
    }

    void MoveInLineOfSight(Unit* /*who*/) override { }
    void AttackStart(Unit* /*who*/) override { }

    void MovementInform(uint32 type, uint32 id) override
    {
        if (type != EFFECT_MOTION_TYPE || id != kLeapPoint)
            return;
        _jumpMs = 0;
        Player* p = _target.IsEmpty() ? nullptr : ObjectAccessor::GetPlayer(*me, _target);
        bool const hit = p && p->IsAlive() && !IsWrapped(p) && me->GetExactDist2d(p) <= Tune::kLeapHitYd;
        if (hit)
            me->CastSpell(p, SPELL_LEAP, true);
        if (boss_marli_rework* ai = FightingMarli(me))
            ai->NoteLeap(p, hit);
        _target.Clear();
    }

    void UpdateAI(uint32 diff) override
    {
        boss_marli_rework* ai = FightingMarli(me);
        if (!ai || !me->IsAlive())
            return;
        if (_jumpMs)
        {
            // A jump with no landing callback (a stun mid-air, a path refused) is dropped.
            _jumpMs = _jumpMs > diff ? _jumpMs - diff : 0;
            if (!_jumpMs)
                _target.Clear();
            return;
        }
        if (_leapMs > diff)
        {
            _leapMs -= diff;
            return;
        }
        _leapMs = Tune::kLeapEveryMs;
        if (IsHeld(me))
            return;
        Player* p = ai->LeapTarget(me);
        if (!p)
            return;
        _target = p->GetGUID();
        _jumpMs = kLeapStuckMs;
        me->GetMotionMaster()->MoveJump(p->GetPosition(), kLeapSpeedXY, kLeapSpeedZ, kLeapPoint);
    }

private:
    ObjectGuid _target;
    uint32 _leapMs = 0;
    uint32 _jumpMs = 0;
};

// =====================================================================================================================
// Spell scripts
// =====================================================================================================================

// ML7, ML11 (rule 14, rule 27): the Volley and the bursts hit only units fighting the caster, never a wrapped player.
class spell_zg_marli_fight_only : public SpellScript
{
    PrepareSpellScript(spell_zg_marli_fight_only);

    void Filter(std::list<WorldObject*>& targets)
    {
        Unit* caster = GetCaster();
        targets.remove_if([caster](WorldObject* o)
        {
            Unit* u = o ? o->ToUnit() : nullptr;
            return !caster || !u || IsWrapped(u) || !u->IsInCombatWith(caster);
        });
    }

    void Register() override
    {
        OnObjectAreaTargetSelect += SpellObjectAreaTargetSelectFn(spell_zg_marli_fight_only::Filter, EFFECT_ALL,
            TARGET_UNIT_SRC_AREA_ENEMY);
    }
};

// ML8: each Drain Life tick heals her 0.5% of her health (the heal spell's amount set here; rounded down, rule 26).
class spell_zg_marli_drain_life : public AuraScript
{
    PrepareAuraScript(spell_zg_marli_drain_life);

    void OnTick(AuraEffect const* /*aurEff*/)
    {
        Unit* caster = GetCaster();
        if (!caster || !caster->IsAlive())
            return;
        caster->CastCustomSpell(SPELL_DRAIN_LIFE_HEAL, SPELLVALUE_BASE_POINT0,
            int32(PctOfMax(caster->GetMaxHealth(), Tune::kDrainHealBasisPoints)), caster, true);
    }

    void Register() override
    {
        OnEffectPeriodic += AuraEffectPeriodicFn(spell_zg_marli_drain_life::OnTick, EFFECT_0,
            SPELL_AURA_PERIODIC_DAMAGE);
    }
};

// ML11, ML12 (H): a burst or a leap that hits leaves Brood Venom (refreshed, never stacked: the aura's own row).
class spell_zg_marli_venom_rider : public SpellScript
{
    PrepareSpellScript(spell_zg_marli_venom_rider);

    void Rider()
    {
        Unit* caster = GetCaster();
        Unit* hit = GetHitUnit();
        if (caster && hit && hit->IsAlive())
            caster->CastSpell(hit, SPELL_BROOD_VENOM, true);
    }

    void Register() override
    {
        AfterHit += SpellHitFn(spell_zg_marli_venom_rider::Rider);
    }
};

// =====================================================================================================================
// `.dbtest zg marli ...`
// =====================================================================================================================

namespace
{
    bool HandleInfo(ChatHandler* handler)
    {
        return ZgTest::ShowBossInfo(handler, kEntry, kSlot);
    }

    boss_marli_rework* GmMarli(ChatHandler* handler)
    {
        Creature* boss = ZgTest::FindBoss(handler, kEntry);
        if (!boss)
            return nullptr;
        boss_marli_rework* ai = boss->IsAIEnabled ? dynamic_cast<boss_marli_rework*>(boss->AI()) : nullptr;
        if (!ai)
            handler->SendErrorMessage("Mar'li does not run boss_marli_rework.");
        return ai;
    }

    bool HandleState(ChatHandler* handler)
    {
        boss_marli_rework* ai = GmMarli(handler);
        if (!ai)
            return false;
        ai->PrintState(handler);
        return true;
    }

    template <Kit K>
    bool HandleMech(ChatHandler* handler)
    {
        boss_marli_rework* ai = GmMarli(handler);
        if (!ai)
            return false;
        if (!ai->InFight())
        {
            handler->SendErrorMessage("Mar'li is not in a fight.");
            return false;
        }
        bool const ok = ai->FireNow(K, nullptr);
        ai->FightLog("test", Acore::StringFormat("gm={} mech={} fired={}", handler->GetPlayer() ?
            handler->GetPlayer()->GetName() : std::string("console"), KitName(K), ok ? 1 : 0));
        handler->PSendSysMessage("Mar'li: {} {}.", KitName(K), ok ? "fired" : "refused");
        return true;
    }

    ChatCommandTable const& MarliTestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info", HandleInfo, SEC_GAMEMASTER, Console::No },
            { "state", HandleState, SEC_GAMEMASTER, Console::No },
            { "wrap", HandleMech<Kit::Wrap>, SEC_GAMEMASTER, Console::No },
            { "brood", HandleMech<Kit::Brood>, SEC_GAMEMASTER, Console::No },
            { "spray", HandleMech<Kit::WebSpray>, SEC_GAMEMASTER, Console::No },
            { "corrosive", HandleMech<Kit::Corrosive>, SEC_GAMEMASTER, Console::No },
            { "shock", HandleMech<Kit::PoisonShock>, SEC_GAMEMASTER, Console::No },
            { "volley", HandleMech<Kit::Volley>, SEC_GAMEMASTER, Console::No },
            { "drain", HandleMech<Kit::DrainLife>, SEC_GAMEMASTER, Console::No },
            { "enlarge", HandleMech<Kit::Enlarge>, SEC_GAMEMASTER, Console::No },
            { "mother", HandleMech<Kit::MotherFeeds>, SEC_GAMEMASTER, Console::No },
            { "wave", HandleMech<Kit::MixedWave>, SEC_GAMEMASTER, Console::No },
            { "enrage", HandleMech<Kit::HardEnrage>, SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_marli_rework()
{
    RegisterDungeonReworkCreatureAI(boss_marli_rework, ZulGurubRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_marli_cocoon_rework, ZulGurubRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_marli_brood_rework, ZulGurubRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_marli_webber_rework, ZulGurubRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_marli_burster_rework, ZulGurubRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_marli_leaper_rework, ZulGurubRework::kInstanceScriptName);
    RegisterSpellScript(spell_zg_marli_fight_only);
    RegisterSpellScript(spell_zg_marli_drain_life);
    RegisterSpellScript(spell_zg_marli_venom_rider);
    ZgTest::RegisterBoss(kKey, MarliTestCommands());
}
