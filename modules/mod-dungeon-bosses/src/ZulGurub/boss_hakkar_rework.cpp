/*
 * mod-dungeon-bosses, Zul'Gurub D10: Hakkar the Soulflayer (boss_hakkar_rework; creature 14834), The Blood God Drinks
 * (SPEC docs/dungeons/zul-gurub-rework.md "## Hakkar", HK1-HK8, rulings 128-138; HANDOFF section 3.7.10, section 7
 * #22 A, #7 A, Df-7, Df-12, Df-13, Df-21, Df-28). The raid boss frame (DungeonKit::RaidBossAI) owns the count, the
 * health per player, the test knobs, the pull and kill lines, the loot count and the one end order; this file runs his
 * fight on a 60 s cycle that ends in a drink. Every number is HakkarLogic.h's.
 *
 *   HK1 Blood Siphon      every 60 s for 8 s from every player within reach (ruling 129: no range, no way out, no
 *                         stun): 3% a second each; each player is an equal share of a cup of 5% of his health, a
 *                         poisoned share hurts him (the player's cast), a clean one heals him (heroic three times).
 *                         Bots: the BM-Z3 ledger's soak window (into a poisoned pool 8 s before, out as it starts)
 *   HK2 Sons of Hakkar    at 25 s, 2 (H 3) at scripted points on the deck's edge (section 7 #22 A; the stock Sons
 *                         below stay trash); 4,500 (H 5,000) a player; on the off tank first (rule 17), each with a
 *                         kill spot on clean floor (BM-Z3); a Son in a pool heals 10% a second; heroic: a Son alive
 *                         at the drink is drunk dry and heals him 5%
 *   HK3 the pools         a dead Son leaves an 8 yd pool for the rest of the fight (the ledger, a purple ring and the
 *                         nature disc): 2% a second inside and Poisonous Blood (1% a second, 15 s after leaving,
 *                         never cured by bots: the descriptor's hold and mod-playerbots' multiplier, Df-28)
 *   HK4 Corrupted Blood   at 20 and 45 s (H 43) on 1 per 5, tanks too: 12 s, 5% every 2 s; jumps within 5 yd (H 8,
 *                         restarting on both); heroic: a carrier who touches a pool spoils it for good (black, the
 *                         void disc, the emote) and a black pool corrupts whoever stands in it. Bots: a RunOut on
 *                         every carrier; the ledger gives normal carriers a pool of their own, keeps heroic ones out
 *   HK5 the pledge        at 52 s 1 per 5 are whispered and get Hakkar's Favor (+5%, 10 s, cancelable); a favored
 *                         player he drinks from gives him a Blood Frenzy stack (+5%, no cap) and gets +30% for 10 s.
 *                         Bots keep it until his stacks reach the difficulty's count (BM-Z1 KeepBuffEntry)
 *   HK6 Soul Flay         a stack on his tank every 10 s (+10% damage taken, 30 s); a BM event swap after each drink
 *   HK7 Dread (H)         at 47 s every player on the deck flees for 2 s (Magic: the fear removal reward)
 *   HK8 the tenth drink   the drink at 10:00 never ends and poison no longer harms him
 *
 * Retired (SPEC "Stock kit"): Cause Insanity, Enrage, the stock aspects, Hakkar Power 24692 / 24693 (S0 disables them,
 * ruling 9, Df-7) and his taunt immunity (Df-12: the creature's set becomes -273, hakkar.py). The arena is the deck
 * polygon with both stair heads (section 7 #22 A; NAVMESH 10), a leash: he evades 2 s after leaving it.
 *
 * The hard mode (D10H, Aspects) fights on this AI through HakkarFight.h. `.dbtest zg hakkar <subcommand>` fires one
 * mechanic now (the table at the end).
 *
 * Mirrored stock code (AGENTS.md credit rule): the drink's "a poisoned player's share is cast at him by the player,
 * a clean one heals him" and the pull yell are src/server/scripts/EasternKingdoms/ZulGurub/boss_hakkar.cpp's behavior
 * (spell_blood_siphon; git blame -w: UltraNix, Yehonal, Nefertumm, Skjalf, avarishd, Maelthyr, Kargatum, Francesco
 * Borzi, Kitzunu, Winfidonarleyan; AzerothCore), rewritten on the raid frame. Its five area trigger speeches and its
 * spell scripts stay stock and untouched. Nothing else is mirrored.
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
#include "HakkarFight.h"
#include "HakkarLogic.h"
#include "InstanceScript.h"
#include "Map.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "Random.h"
#include "ScriptedCreature.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include "ZulGurubKit.h"
#include "ZulGurubRework.h"
#include "ZulGurubTestCommand.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <memory>
#include <string>
#include <vector>

using namespace Acore::ChatCommands;
using namespace ZulGurubRework;
using namespace ZgHakkar;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;

// ---- the hard mode's registration (HakkarFight.h) ------------------------------------------------------------------

namespace
{
    struct HardModeRegistration
    {
        HakkarHardModeFactory factory;
        uint32 healthPerPlayer = 0;
    };

    HardModeRegistration& Registration()
    {
        static HardModeRegistration registration;
        return registration;
    }
}

namespace ZgHakkar
{
    void RegisterHakkarHardMode(HakkarHardModeFactory factory, uint32 healthPerPlayer)
    {
        Registration().factory = std::move(factory);
        Registration().healthPerPlayer = healthPerPlayer;
    }

    bool HasHakkarHardMode()
    {
        return static_cast<bool>(Registration().factory);
    }

    uint32 HakkarHardModeHealthPerPlayer()
    {
        return HasHakkarHardMode() ? Registration().healthPerPlayer : 0;
    }

    std::unique_ptr<HakkarHardMode> CreateHakkarHardMode(Creature* boss)
    {
        return HasHakkarHardMode() ? Registration().factory(boss) : nullptr;
    }
}

namespace
{
    uint32 constexpr kNever = std::numeric_limits<uint32>::max();

    // The raid's loot (WP L-2): max(1, floor(held / 5)) distinct items of this pool at OnKill. The heroic pool is
    // the ladder's heroic list too (HakkarHardModeLogic.h kLadderHeroicListRef; the Heart and the side rolls are
    // the lootid's own rows).
    uint32 constexpr kLootListNormal = 1700920;
    uint32 constexpr kLootListHeroic = 1700958;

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

    int32 ClampBp(uint64 value)
    {
        return int32(std::min<uint64>(value, uint64(std::numeric_limits<int32>::max())));
    }

    // The deck (NAVMESH 10, HakkarLogic.h): the bots' bounds, the leash, the ledger's floor.
    BossMechanics::SpotBounds const& DeckSpotBounds()
    {
        static BossMechanics::SpotBounds const bounds = []
        {
            std::vector<Position> points;
            points.reserve(kDeckOutline.size());
            for (ZgHakkar::Vec2 const& p : kDeckOutline)
                points.emplace_back(p.x, p.y, kDeckFloorZ);
            return BossMechanics::SpotBounds().Polygon(std::move(points), kDeckZMin, kDeckZMax);
        }();
        return bounds;
    }

    DungeonKit::Arena DeckArena()
    {
        std::vector<DungeonKit::Vec2> points;
        points.reserve(kDeckOutline.size());
        for (ZgHakkar::Vec2 const& p : kDeckOutline)
            points.push_back(DungeonKit::Vec2{ p.x, p.y });
        return DungeonKit::Arena(DungeonKit::ArenaRegion::Polygon(std::move(points), kDeckZMin, kDeckZMax));
    }

    BossMechanics::Pools::Deck LedgerDeck()
    {
        BossMechanics::Pools::Deck deck;
        std::vector<BossMechanics::Geo::Vec3> outline;
        for (ZgHakkar::Vec2 const& p : kDeckOutline)
            outline.push_back(BossMechanics::Geo::Vec3{ p.x, p.y, kDeckFloorZ });
        std::vector<BossMechanics::Geo::Vec3> hole;
        for (ZgHakkar::Vec2 const& p : kDeckHole)
            hole.push_back(BossMechanics::Geo::Vec3{ p.x, p.y, kDeckFloorZ });
        deck.Outline(std::move(outline)).Hole(std::move(hole));
        return deck;
    }

    // What the registry's callbacks hand the update (RB-19: never act inside a registry callback; raw guids only).
    struct HitQueue
    {
        uint32 fight = 0;
        std::vector<std::pair<uint32, uint64>> spoiled;     // (pool, the corrupted player)
    };

    // A pool's look: the disc creature laid with it.
    struct PoolLook
    {
        uint32 pool = 0;
        ObjectGuid disc;
        float radius = Tune::kPoolRadiusYd;
        bool spoiled = false;
    };

    // Everything one fight owns (RB-1: reset as one value at the pull and at the end; nothing is saved, RB-2).
    struct FightState
    {
        std::vector<BeatAt> beats;
        uint32 cycle = 0;
        uint32 fired = 0;                   // the beats of this cycle that ran (bit = Beat)

        // the drink
        uint32 drinks = 0;                  // started (the tenth never ends)
        bool drinking = false;
        bool tenth = false;
        bool test = false;
        uint32 drinkStartMs = 0;
        uint32 drinkTickAt = kNever;
        uint32 drinkEndsAt = kNever;
        uint32 drinkTicks = 0;
        uint32 drinkersAtStart = 0;
        std::vector<ObjectGuid> drinkers;
        bool reacted = false;
        uint64 cupHeal = 0;
        uint64 cupHarm = 0;
        uint32 lastClean = 0;
        uint32 lastPoisoned = 0;

        uint32 soulFlayAt = Tune::kSoulFlayEveryMs;
        uint32 runOutAt = 0;
        uint32 holdMeleeUntil = 0;

        MechanicHandle pools;
        MechanicHandle runOut;
        std::vector<PoolLook> looks;
        std::vector<MechanicHandle> killSpots;
        std::vector<MechanicHandle> tracked;
        std::vector<ObjectGuid> trackedSummons;
        std::vector<std::vector<ObjectGuid>> waves;
        std::vector<ObjectGuid> drunkSons;

        // counts (the kill line, `.dbtest zg hakkar state`; the clears read the per-mechanic lines)
        uint32 sonsUp = 0;
        uint32 sonsDied = 0;
        uint32 sonsDrunk = 0;
        uint32 sonHeals = 0;
        uint32 poolsLaid = 0;
        uint32 poolsSpoiled = 0;
        uint32 corrupts = 0;
        uint32 jumps = 0;
        uint32 pledges = 0;
        uint32 paid = 0;
        uint32 dreads = 0;
        uint64 healedTotal = 0;
        uint64 harmedTotal = 0;
    };
}

struct boss_hakkar_rework : public DungeonKit::RaidBossAI, public HakkarFight
{
    explicit boss_hakkar_rework(Creature* creature)
        : RaidBossAI(creature, kSlot, MakeSpec()), _queue(std::make_shared<HitQueue>())
    {
        _arena.Configure(DeckArena(), DungeonKit::LeashPreset("zg hakkar arena"));
    }

    static DungeonKit::RaidBossSpec MakeSpec()
    {
        DungeonKit::RaidBossSpec spec;
        spec.dungeon = kLogDungeon;
        spec.key = kKey;
        spec.healthPerPlayer = Tune::kHealthPerPlayer;
        spec.heroicHealthPerPlayer = Tune::kHeroicHealthPerPlayer;
        // Section 7 #7 A: the hard mode items draw into the ladder chest by script (D10H), never by the loot bit.
        spec.hardModeLoot = false;
        // The players' auras of the fight (stripped map-wide at its end by the frame).
        spec.fightAuras = { SPELL_POISONOUS_BLOOD, SPELL_CORRUPTED_BLOOD, SPELL_FAVOR, SPELL_FAVOR_PAID,
            SPELL_SOUL_FLAY, SPELL_DREAD };
        return spec;
    }

    static boss_hakkar_rework* Of(Unit* unit)
    {
        Creature* c = unit ? unit->ToCreature() : nullptr;
        if (!c || c->GetEntry() != kEntry || !c->IsAIEnabled)
            return nullptr;
        return dynamic_cast<boss_hakkar_rework*>(c->AI());
    }

    // The fighting Hakkar of `obj`'s instance (his slot's guid), else nullptr.
    static boss_hakkar_rework* InInstanceOf(WorldObject* obj)
    {
        InstanceScript* instance = obj ? ZulGurubKit::ZgInstance(obj) : nullptr;
        if (!instance)
            return nullptr;
        Creature* boss = ObjectAccessor::GetCreature(*obj, instance->GetGuidData(kSlot));
        boss_hakkar_rework* ai = Of(boss);
        return ai && ai->InFight() ? ai : nullptr;
    }

    // Ruling 9, section 7 #4 A: a heroic pull with at least one aspect is the hard mode (the instance's latch).
    bool IsHardModePull() const override
    {
        return ZulGurubKit::IsHardModePull(me, kSlot);
    }

    // The aspects in force at the pull, on the pull line (rule 33).
    int32 PullAspects() const override
    {
        return int32(ZulGurubKit::AspectCount(ZulGurubKit::ZgInstance(me)));
    }

    uint32 HealthPerPlayer() const override
    {
        if (HardMode() && HakkarHardModeHealthPerPlayer())
            return HakkarHardModeHealthPerPlayer();
        return RaidBossAI::HealthPerPlayer();
    }

    // ---- HakkarFight -----------------------------------------------------------------------------------------------

    Creature* Hakkar() override { return me; }
    DungeonKit::RaidBossAI& Frame() override { return *this; }
    bool Heroic() const override { return RaidBossAI::Heroic(); }
    HakkarHardMode* ActiveHardMode() override { return InFight() ? _hm.get() : nullptr; }
    uint32 FightMs() const override { return RaidBossAI::FightMs(); }
    uint32 Held() const override { return RaidBossAI::Held(); }
    uint32 Targets(uint32 perK) const override { return RaidBossAI::Targets(perK); }
    uint32 DrinksStarted() const override { return _f.drinks; }
    bool Drinking() const override { return _f.drinking; }
    MechanicHandle PoolLedger() const override { return _f.pools; }
    BossMechanics::SpotBounds const& DeckBounds() const override { return DeckSpotBounds(); }
    void HoldMelee(uint32 untilMs) override { _f.holdMeleeUntil = std::max(_f.holdMeleeUntil, untilMs); }
    void Track(MechanicHandle handle) override { if (handle) _f.tracked.push_back(handle); }
    void TrackSummon(Creature* summon) override { if (summon) _f.trackedSummons.push_back(summon->GetGUID()); }
    void Say(uint8 group, WorldObject const* target = nullptr) override { Talk(group, target); }

    void Log(char const* mechanic, std::string const& detail = {}) override
    {
        RaidBossAI::Log(mechanic, detail);
    }

    void LogCycle(char const* mechanic, std::string const& detail = {}) override
    {
        RaidBossAI::LogCycle(mechanic, detail);
    }

    // Rule 14: the picks' pool, the players on the deck.
    std::vector<Player*> DeckPlayers() override
    {
        std::vector<Player*> out;
        for (auto const& ref : me->GetMap()->GetPlayers())
        {
            Player* p = ref.GetSource();
            if (!p || !p->IsInWorld() || !p->IsAlive() || p->IsGameMaster())
                continue;
            if (!InOutline(p->GetPositionX(), p->GetPositionY()) || !InDeckZ(p->GetPositionZ()))
                continue;
            out.push_back(p);
        }
        return out;
    }

    Position OnDeckFloor(float x, float y, Position const& fallback) const override
    {
        if (!InOutline(x, y))
            return Position(fallback.GetPositionX(), fallback.GetPositionY(), fallback.GetPositionZ());
        float const z = me->GetMapHeight(x, y, kDeckZMax + 2.f);
        if (z <= INVALID_HEIGHT || !InDeckZ(z))
            return Position(fallback.GetPositionX(), fallback.GetPositionY(), fallback.GetPositionZ());
        return Position(x, y, z);
    }

    // ---- the pools ----

    uint32 AddPool(Position const& at, float radius, Unit const* source, char const* why) override
    {
        if (!_f.pools)
            return 0;
        Position const floor = OnDeckFloor(at.GetPositionX(), at.GetPositionY(), at);
        uint32 const id = Mechanic::PoolAdd(me, _f.pools, floor, radius, Ms(0), source);
        if (!id)
        {
            RaidBossAI::Log("pool", Acore::StringFormat("refused why={} at={:.1f},{:.1f}", why,
                floor.GetPositionX(), floor.GetPositionY()));
            return 0;
        }
        PoolLook look;
        look.pool = id;
        look.radius = radius;
        if (Creature* disc = me->SummonCreature(NPC_POOL, floor, TEMPSUMMON_MANUAL_DESPAWN))
        {
            disc->SetDisplayId(kDisplayPoolPoisoned, DiscScale(radius));
            look.disc = disc->GetGUID();
        }
        _f.looks.push_back(look);
        ++_f.poolsLaid;
        LogCycle("pool", Acore::StringFormat("laid id={} r={:.0f} why={} at={:.1f},{:.1f} pools={} clean={:.0f}%",
            id, radius, why, floor.GetPositionX(), floor.GetPositionY(), _f.looks.size(), CleanPct()));
        return id;
    }

    bool RemovePool(uint32 pool, char const* why) override
    {
        if (!_f.pools || !Mechanic::PoolRemove(me, _f.pools, pool))
            return false;
        auto it = std::find_if(_f.looks.begin(), _f.looks.end(), [pool](PoolLook const& l) { return l.pool == pool; });
        if (it != _f.looks.end())
        {
            if (Creature* disc = me->GetMap()->GetCreature(it->disc))
                disc->DespawnOrUnsummon();
            _f.looks.erase(it);
        }
        RaidBossAI::Log("pool", Acore::StringFormat("removed id={} why={} pools={}", pool, why, _f.looks.size()));
        return true;
    }

    bool SpoilPool(uint32 pool, Unit const* by, char const* why) override
    {
        if (!_f.pools || !Mechanic::PoolSpoil(me, _f.pools, pool, by))
            return false;
        SpoilLook(pool, by ? by->GetGUID().GetRawValue() : 0, why);
        return true;
    }

    float GrowPool(uint32 pool, float yd, char const* why) override
    {
        if (!_f.pools)
            return 0.f;
        float const r = Mechanic::PoolGrow(me, _f.pools, pool, yd);
        if (r <= 0.f)
            return 0.f;
        for (PoolLook& l : _f.looks)
            if (l.pool == pool)
            {
                l.radius = r;
                if (Creature* disc = me->GetMap()->GetCreature(l.disc))
                    disc->SetDisplayId(l.spoiled ? kDisplayPoolSpoiled : kDisplayPoolPoisoned, DiscScale(r));
            }
        RaidBossAI::Log("pool", Acore::StringFormat("grown id={} r={:.1f} why={}", pool, r, why));
        return r;
    }

    BossMechanics::Pools::Pool const* PoolAt(Position const& at) override
    {
        return _f.pools ? Mechanic::PoolAt(me, _f.pools, at) : nullptr;
    }

    BossMechanics::Pools::State const* Pools() override
    {
        return _f.pools ? Mechanic::PoolsRead(me, _f.pools) : nullptr;
    }

    // ---- the Sons ----

    std::vector<Creature*> Sons() override
    {
        std::vector<Creature*> out;
        for (std::vector<ObjectGuid> const& wave : _f.waves)
            for (ObjectGuid const& guid : wave)
                if (Creature* son = me->GetMap()->GetCreature(guid))
                    if (son->IsAlive())
                        out.push_back(son);
        return out;
    }

    std::vector<ObjectGuid> WaveSons(uint32 wave) const override
    {
        return wave < _f.waves.size() ? _f.waves[wave] : std::vector<ObjectGuid>();
    }

    void RefreshDescriptor() override
    {
        bool const heroic = RaidBossAI::Heroic();
        BossMechanics::Descriptor d;
        // HK3: Poisonous Blood is never cured by a bot (SPEC "Bots"; a held entry: its condition never holds). The
        // mod-playerbots Zul'Gurub multiplier holds it too (Df-28, WP-PB adds this copy's id).
        d.dispels.push_back(BossMechanics::DispelEntry(SPELL_POISONOUS_BLOOD, 1, false, Milliseconds(0),
            BossMechanics::Condition::Not(BossMechanics::Condition::Always())));
        // HK7 (heroic): the fear removal is the reward (Magic).
        if (heroic)
            d.dispels.push_back(BossMechanics::DispelEntry(SPELL_DREAD, 3, true));
        // HK2: the Sons die first; the off tank picks them up (rule 17).
        d.targets.emplace_back(uint32(NPC_SON), int8(1), BossMechanics::Who::Dps);
        d.targets.emplace_back(uint32(NPC_SON), int8(2), BossMechanics::Who::AssistTank);
        // HK6: the swap is an event after each drink (swapAtStacks 0: events only).
        d.tauntSwaps.emplace_back(uint32(kEntry), uint32(SPELL_SOUL_FLAY), uint8(0));
        // HK5: keep the Favor until he has the difficulty's Blood Frenzy count, then cancel it.
        d.keepBuffs.push_back(BossMechanics::KeepBuffEntry(SPELL_FAVOR)
            .CancelAtOwnerStacks(SPELL_BLOOD_FRENZY, BotFrenzyStacks(heroic)));
        if (_hm)
            _hm->ConfigureDescriptor(*this, d);
        Mechanic::Describe(me, std::move(d));
    }

    // ---- the scripts' calls ----------------------------------------------------------------------------------------

    // A Son's DamageTaken (npc_zg_hakkar_son): the hard mode's Oath clamps here.
    void SonDamageTaken(Creature* son, Unit* attacker, uint32& damage)
    {
        if (_hm && InFight())
            _hm->OnSonDamageTaken(*this, son, attacker, damage);
    }

    // ---- `.dbtest zg hakkar <mechanic>` ----------------------------------------------------------------------------

    bool TestDrink() { return InFight() && !_f.drinking && StartDrink(_f.drinks + 1, true); }
    bool TestTenth() { return InFight() && !_f.drinking && StartDrink(Tune::kTenthDrink, true); }
    bool TestSons() { return InFight() && SummonSons("test") > 0; }
    bool TestCorrupt() { return InFight() && Corrupt("test") > 0; }
    bool TestPledge() { return InFight() && Pledge("test") > 0; }
    bool TestDread() { return InFight() && RaidBossAI::Heroic() && Dread("test") > 0; }
    bool TestFlay() { return InFight() && SoulFlay("test"); }

    bool TestPool(Player* at)
    {
        return InFight() && at && AddPool(at->GetPosition(), Tune::kPoolRadiusYd, nullptr, "test") != 0;
    }

    bool TestSpoil(Player* at)
    {
        if (!InFight() || !at)
            return false;
        BossMechanics::Pools::Pool const* pool = PoolAt(at->GetPosition());
        if (!pool)
            return false;
        uint32 const id = pool->id;
        return SpoilPool(id, at, "test");
    }

    void PrintState(ChatHandler* handler)
    {
        uint32 const now = FightMs();
        handler->PSendSysMessage("hakkar: {} fight {}s cycle {} (+{}s) held {} heroic {} hardmode {} hp {:.1f}%",
            InFight() ? "in" : "out of", now / 1000, CycleOf(now), OffsetIn(now) / 1000, Held(),
            RaidBossAI::Heroic() ? 1 : 0, HardMode() ? 1 : 0, me->GetHealthPct());
        handler->PSendSysMessage("hakkar: drinks {} drinking {} tenth {} (ends {}) next drink {}; soul flay {}; "
            "melee hold {}", _f.drinks, _f.drinking ? 1 : 0, _f.tenth ? 1 : 0, Until(_f.drinkEndsAt, now),
            Until(_f.drinking ? kNever : DrinkAtMs(CycleOf(now) + 1), now), Until(_f.soulFlayAt, now),
            Until(_f.holdMeleeUntil > now ? _f.holdMeleeUntil : kNever, now));
        handler->PSendSysMessage("hakkar: pools {} (spoiled {}) clean floor {:.0f}%; sons up {} died {} drunk {} "
            "healed in pools {}; corrupted casts {} jumps {}; pledges {} paid {} frenzy {}; dreads {}",
            _f.looks.size(), _f.poolsSpoiled, CleanPct(), _f.sonsUp, _f.sonsDied, _f.sonsDrunk, _f.sonHeals,
            _f.corrupts, _f.jumps, _f.pledges, _f.paid, DungeonKit::Stacks(me, SPELL_BLOOD_FRENZY), _f.dreads);
        handler->PSendSysMessage("hakkar: cup healed {} harmed {} (this drink {} / {}; last tick clean {} poisoned {})",
            _f.healedTotal, _f.harmedTotal, _f.cupHeal, _f.cupHarm, _f.lastClean, _f.lastPoisoned);
        if (BossMechanics::Pools::State const* s = Pools())
            handler->PSendSysMessage("hakkar: ledger pools {} last drink {} soaked {} missed {} of {}", s->pools.size(),
                s->last.id, s->last.soaked, s->last.missed, s->last.expected);
        if (_hm)
            handler->PSendSysMessage("hakkar: hard mode {}", _hm->StateLine());
        handler->PSendSysMessage("hakkar: {}", StateLine());
    }

protected:
    void OnPull(Unit* /*who*/) override
    {
        _f = FightState{};
        ++_serial;
        _queue->fight = _serial;
        _queue->spoiled.clear();
        bool const heroic = RaidBossAI::Heroic();
        _f.beats = CycleBeats(heroic);
        _arena.Engage(me);

        if (HardMode())
        {
            _hm = CreateHakkarHardMode(me);
            if (!_hm)
                RaidBossAI::Log("hardmode", "warning=no-factory running=heroic");
        }

        Talk(TEXT_PULL);

        // HK1-HK4: the pool ledger (one registry mechanic). Who soaks: everyone but his tank (the role provider's
        // tank is his victim: he is held on clean floor beside a pool, SPEC "Roles"). Heroic carriers spoil a pool.
        std::weak_ptr<HitQueue> queue = _queue;
        uint32 const serial = _serial;
        BossMechanics::Pools::Spec spec;
        spec.CorruptAura(SPELL_CORRUPTED_BLOOD, heroic).OnDeck(LedgerDeck())
            .OnSpoiled([queue, serial](uint32 pool, uint64 player)
            {
                if (std::shared_ptr<HitQueue> q = queue.lock())
                    if (q->fight == serial)
                        q->spoiled.emplace_back(pool, player);
            });
        if (_hm)
            _hm->ConfigurePools(*this, spec);
        {
            BossMechanics::Eligibility soakers;
            soakers.roles = BossMechanics::Role::Healer | BossMechanics::Role::Damage;
            soakers.playersOnly = true;
            MechanicRef ref = Mechanic::PoolLedger(me, spec);
            ref.Eligible(soakers).Color(BossMechanics::Color::Purple).Tag(TAG_POOLS);
            _f.pools = ref.Handle();
        }
        if (!_f.pools)
            RaidBossAI::Log("pools", "warning=ledger-refused");

        RegisterDrink(1);
        RefreshDescriptor();
        RaidBossAI::Log("plan", Acore::StringFormat("sons_per_wave={} son_health={} corrupt={} pledge={} jump={:.0f}yd "
            "bot_frenzy={} dread={} spots={} deck={:.0f}sqyd hm={}", SonsPerWave(heroic), SonHealthNow(),
            Targets(Tune::kCorruptPerK), Targets(Tune::kPledgePerK), CorruptJumpYd(heroic), BotFrenzyStacks(heroic),
            heroic ? 1 : 0, SonSpots().size(), DeckArea(), _hm ? 1 : 0));
        if (_hm)
            _hm->OnEngage(*this);
    }

    void OnFightEnd(DungeonKit::Raid::FightEnd why) override
    {
        bool const died = why == DungeonKit::Raid::FightEnd::Kill;
        if (_hm)
            _hm->OnEnd(*this, died);
        for (MechanicHandle h : { _f.runOut, _f.pools })
            if (h)
                Mechanic::Cancel(me, h);
        for (MechanicHandle h : _f.killSpots)
            Mechanic::Cancel(me, h);
        for (MechanicHandle h : _f.tracked)
            Mechanic::Cancel(me, h);
        for (ObjectGuid const& guid : _f.trackedSummons)
            if (Creature* summon = me->GetMap()->GetCreature(guid))
                summon->DespawnOrUnsummon();
        for (uint32 spell : { uint32(SPELL_SIPHON_POSE), uint32(SPELL_ENDLESS_THIRST), uint32(SPELL_BLOOD_FRENZY) })
            me->RemoveAurasDueToSpell(spell);
        _arena.Reset();
        RaidBossAI::Log("end", Acore::StringFormat("why={} drinks={} tenth={} waves={} sons_died={} drunk={} pools={} "
            "spoiled={} corrupts={} jumps={} pledges={} paid={} healed={} harmed={}",
            DungeonKit::Raid::FightEndName(why), _f.drinks, _f.tenth ? 1 : 0, _f.waves.size(), _f.sonsDied,
            _f.sonsDrunk, _f.looks.size(), _f.poolsSpoiled, _f.corrupts, _f.jumps, _f.pledges, _f.paid,
            _f.healedTotal, _f.harmedTotal));
        _f = FightState{};
        _hm.reset();
        ++_serial;
        _queue->fight = _serial;
        _queue->spoiled.clear();
    }

    void OnKill(Unit* /*killer*/) override
    {
        Talk(TEXT_DEATH);
        // L-2: his list on the corpse (rule 1: loot adds only here; the Heart and the side rolls are the lootid's
        // own rows). D10H: the ladder chest, DATA_HAKKAR_LADDER and Godslayer (Df-21) in its OnKill.
        AddLoot(RaidBossAI::Heroic() ? kLootListHeroic : kLootListNormal);  // rule 1: the one allowed loot add
        if (_hm)
            _hm->OnKill(*this);
    }

    std::string KillDetail() const override
    {
        return Acore::StringFormat("drinks={} waves={} pools={} spoiled={} frenzy={}", _f.drinks, _f.waves.size(),
            _f.looks.size(), _f.poolsSpoiled, DungeonKit::Stacks(me, SPELL_BLOOD_FRENZY));
    }

    std::string PullDetail() const override
    {
        return Acore::StringFormat("sons={} son_health={}", SonsPerWave(RaidBossAI::Heroic()), SonHealthNow());
    }

    // Sons fight (rule 17 picks their target); the pools' discs are looks; the hard mode names its own.
    bool ZoneSummon(Creature* summon) const override
    {
        if (!summon || summon->GetEntry() == NPC_POOL)
            return false;
        return summon->GetEntry() == NPC_SON || (_hm && _hm->JoinsFight(summon));
    }

    void OnSummoned(Creature* summon) override
    {
        if (!summon)
            return;
        if (summon->GetEntry() == NPC_SON)
        {
            ApplyAddHealth(summon, SonHealth(SonHealthNow(), Clamped()));
            summon->CastSpell(summon, SPELL_SON_ARRIVAL, true);
            if (InFight())
                if (Unit* target = AddTarget(summon))
                {
                    summon->AddThreat(target, 1000.f);
                    summon->AI()->AttackStart(target);
                }
            ++_f.sonsUp;
        }
        if (_hm && InFight())
            _hm->OnSummoned(*this, summon);
    }

    void SummonedCreatureDies(Creature* summon, Unit* /*killer*/) override
    {
        if (!summon || summon->GetEntry() != NPC_SON || !InFight())
            return;
        if (std::find(_f.drunkSons.begin(), _f.drunkSons.end(), summon->GetGUID()) != _f.drunkSons.end())
            return;
        ++_f.sonsDied;
        uint32 const pool = AddPool(summon->GetPosition(), Tune::kPoolRadiusYd, summon, "son");
        if (_hm)
            _hm->OnSonDied(*this, summon, pool);
    }

    void DamageDealt(Unit* victim, uint32& damage, DamageEffectType type, SpellSchoolMask mask) override
    {
        RaidBossAI::DamageDealt(victim, damage, type, mask);
        if (_hm && InFight() && type == DIRECT_DAMAGE && victim)
            _hm->OnMeleeHit(*this, victim, damage);
    }

    void OnBeat() override
    {
        uint32 const now = FightMs();
        DrainQueue();
        PoolBeat();
        CorruptJumps();
        if (now >= _f.runOutAt)
            RefreshRunOut(now);
        if (now >= _f.soulFlayAt)
        {
            SoulFlay("beat");
            _f.soulFlayAt += Tune::kSoulFlayEveryMs;
            if (_f.soulFlayAt <= now)
                _f.soulFlayAt = now + Tune::kSoulFlayEveryMs;
        }
        if (_hm)
            _hm->OnBeat(*this);
    }

    void UpdateFight(uint32 diff) override
    {
        if (!_arena.Update(me, diff))
            return;
        uint32 const now = FightMs();
        DrainQueue();
        UpdateBeats(now);
        UpdateDrink(now);
        if (_hm)
            _hm->OnUpdate(*this, diff);
        if (now >= _f.holdMeleeUntil)
            DoMeleeAttackIfReady();
    }

private:
    uint32 SonHealthNow() const
    {
        if (_hm)
            if (uint32 const perPlayer = _hm->SonHealthPerPlayer(*this))
                return perPlayer;
        return SonHealthPerPlayer(RaidBossAI::Heroic());
    }

    // The share of the deck not under a pool (the ledger's own sampling).
    float CleanPct() const
    {
        BossMechanics::Pools::State const* s = _f.pools ? Mechanic::PoolsRead(me, _f.pools) : nullptr;
        if (!s)
            return 100.f;
        return 100.f * BossMechanics::Pools::CleanShare(*s, s->spec.deck);
    }

    // ---- the cycle ----

    void UpdateBeats(uint32 now)
    {
        uint32 const cycle = CycleOf(now);
        if (cycle != _f.cycle)
        {
            _f.cycle = cycle;
            _f.fired = 0;
        }
        uint32 const offset = OffsetIn(now);
        for (BeatAt const& b : _f.beats)
        {
            if (b.offsetMs > offset)
                break;
            uint32 const bit = 1u << uint32(b.beat);
            if (_f.fired & bit)
                continue;
            _f.fired |= bit;
            if (!BeatInCycle(b.beat, cycle))
                continue;
            switch (b.beat)
            {
                case Beat::Drink:
                    if (!_f.drinking)
                        StartDrink(cycle, false);
                    break;
                case Beat::CorruptFirst:
                case Beat::CorruptSecond:
                    Corrupt(BeatName(b.beat));
                    break;
                case Beat::Sons:
                    SummonSons("cycle");
                    break;
                case Beat::Dread:
                    Dread("cycle");
                    break;
                case Beat::Pledge:
                    Pledge("cycle");
                    break;
            }
        }
    }

    // ---- HK1 the drink ----

    // Drink n's soak window for the bots (the ledger; drink n at n x 60 s, the tenth forever).
    void RegisterDrink(uint32 n)
    {
        if (!_f.pools)
            return;
        uint32 const now = FightMs();
        uint32 const at = DrinkAtMs(n);
        BossMechanics::Pools::DrinkSpec s;
        s.In(Ms(at > now ? at - now : 0)).Lead(Ms(Tune::kSoakLeadMs))
            .Duration(IsTenthDrink(n) ? BossMechanics::Pools::kForever : Ms(Tune::kDrinkMs));
        if (_hm)
            _hm->ConfigureDrink(*this, n, s);
        uint32 const id = Mechanic::PoolsDrink(me, _f.pools, s);
        RaidBossAI::Log("drink-window", Acore::StringFormat("n={} id={} at={}s lead={}ms out_by={}ms grow={:.0f} "
            "holders_out={}", n, id, at / 1000, uint32(s.lead.count()), uint32(s.outBy.count()), s.growYd,
            s.holdersOut ? 1 : 0));
    }

    // Everyone the drink reaches (ruling 129: wherever they stand, within the deck's reach).
    std::vector<Player*> Drinkers()
    {
        std::vector<Player*> out;
        for (auto const& ref : me->GetMap()->GetPlayers())
        {
            Player* p = ref.GetSource();
            if (!p || !p->IsInWorld() || !p->IsAlive() || p->IsGameMaster())
                continue;
            if (me->GetExactDist(p) > Tune::kDrinkRangeYd)
                continue;
            out.push_back(p);
        }
        return out;
    }

    bool StartDrink(uint32 n, bool test)
    {
        if (_f.drinking || !n)
            return false;
        uint32 const now = FightMs();
        bool const heroic = RaidBossAI::Heroic();
        _f.drinks = n;
        _f.drinking = true;
        _f.test = test;
        _f.tenth = IsTenthDrink(n);
        _f.drinkStartMs = now;
        _f.drinkTickAt = now;
        _f.drinkEndsAt = _f.tenth ? kNever : now + Tune::kDrinkMs;
        _f.drinkTicks = 0;
        _f.reacted = false;
        _f.cupHeal = 0;
        _f.cupHarm = 0;

        Talk(TEXT_DRINK);
        me->CastSpell(me, SPELL_SIPHON_POSE, true);
        if (_f.tenth)
        {
            Talk(TEXT_TENTH);
            me->CastSpell(me, SPELL_ENDLESS_THIRST, true);
        }

        std::vector<Player*> const drinkers = Drinkers();
        _f.drinkers.clear();
        uint32 paid = 0;
        for (Player* p : drinkers)
        {
            _f.drinkers.push_back(p->GetGUID());
            // HK5: the bargain is paid at the drink.
            if (p->HasAura(SPELL_FAVOR, me->GetGUID()))
            {
                p->RemoveAurasDueToSpell(SPELL_FAVOR, me->GetGUID());
                me->CastSpell(p, SPELL_FAVOR_PAID, true);
                DungeonKit::AddStacks(me, SPELL_BLOOD_FRENZY, 1, me, Tune::kFrenzyMaxStacks);
                ++paid;
            }
        }
        _f.drinkersAtStart = uint32(_f.drinkers.size());
        _f.paid += paid;

        // HK2 (heroic): a Son alive now is drunk dry; it leaves no pool.
        uint32 drunk = 0;
        if (heroic)
            for (Creature* son : Sons())
            {
                int32 bp = ClampBp(PctOf(me->GetMaxHealth(), Tune::kDrunkDryHealPct));
                me->CastCustomSpell(me, SPELL_DRUNK_DRY, &bp, nullptr, nullptr, true);
                _f.drunkSons.push_back(son->GetGUID());
                son->CastSpell(son, SPELL_SON_ARRIVAL, true);
                if (_hm)
                    _hm->OnSonDied(*this, son, 0);
                son->DespawnOrUnsummon(Milliseconds(500));
                ++drunk;
            }
        _f.sonsDrunk += drunk;

        if (!_f.tenth && !test)
            RegisterDrink(n + 1);
        LogCycle("drink", Acore::StringFormat("n={} drinkers={} paid={} frenzy={} sons_drunk={} tenth={} test={}", n,
            _f.drinkersAtStart, paid, DungeonKit::Stacks(me, SPELL_BLOOD_FRENZY), drunk, _f.tenth ? 1 : 0,
            test ? 1 : 0));
        if (_hm)
            _hm->OnDrinkStart(*this, n);
        return true;
    }

    void UpdateDrink(uint32 now)
    {
        if (!_f.drinking)
            return;
        if (now >= _f.drinkTickAt && (_f.tenth || _f.drinkTicks < Tune::kDrinkTicks))
        {
            DrinkTick();
            ++_f.drinkTicks;
            _f.drinkTickAt += Tune::kDrinkTickMs;
            if (_f.drinkTickAt <= now)
                _f.drinkTickAt = now + Tune::kDrinkTickMs;
        }
        if (!_f.tenth && now >= _f.drinkEndsAt)
            EndDrink();
    }

    // One second of the drink: 3% from everyone drunk from, their shares to or from him.
    void DrinkTick()
    {
        bool const heroic = RaidBossAI::Heroic();
        uint32 const maxHealth = me->GetMaxHealth();
        int32 share = int32(ShareTick(maxHealth, _f.drinkersAtStart));
        uint32 clean = 0;
        uint32 poisoned = 0;
        for (ObjectGuid const& guid : _f.drinkers)
        {
            Player* p = ObjectAccessor::GetPlayer(*me, guid);
            if (!p || !p->IsInWorld() || !p->IsAlive() || p->GetMap() != me->GetMap()
                || me->GetExactDist(p) > Tune::kDrinkRangeYd)
                continue;
            me->CastSpell(p, SPELL_SIPHON_DRAIN, true);
            if (p->HasAura(SPELL_POISONOUS_BLOOD))
            {
                ++poisoned;
                // HK8: from the tenth drink poison no longer harms him.
                if (!_f.tenth && share > 0)
                    p->CastCustomSpell(me, SPELL_SIPHON_POISONED, &share, nullptr, nullptr, true);
            }
            else
            {
                ++clean;
                p->CastSpell(me, SPELL_SIPHON_CLEAN, true);
            }
        }
        CupTick const t = CupOf(clean, poisoned, maxHealth, _f.drinkersAtStart, heroic, _f.tenth);
        if (t.heal)
        {
            int32 bp = ClampBp(t.heal);
            me->CastCustomSpell(me, SPELL_SIPHON_HEAL, &bp, nullptr, nullptr, true);
        }
        _f.cupHeal += t.heal;
        _f.cupHarm += t.harm;
        _f.healedTotal += t.heal;
        _f.harmedTotal += t.harm;
        _f.lastClean = clean;
        _f.lastPoisoned = poisoned;
        if (!_f.reacted && clean + poisoned)
        {
            _f.reacted = true;
            Talk(poisoned >= clean ? TEXT_FOUL : TEXT_SWEET);
        }
    }

    void EndDrink()
    {
        uint32 const n = _f.drinks;
        _f.drinking = false;
        _f.drinkTickAt = kNever;
        _f.drinkEndsAt = kNever;
        me->RemoveAurasDueToSpell(SPELL_SIPHON_POSE);
        // HK6: the tanks trade after every drink.
        bool const swapped = Mechanic::TauntSwapNow(me, me, Ms(Tune::kSwapWithinMs));
        uint32 const maxHealth = std::max<uint32>(me->GetMaxHealth(), 1);
        float const net = 100.f * (float(_f.cupHeal) - float(_f.cupHarm)) / float(maxHealth);
        LogCycle("drink-end", Acore::StringFormat("n={} healed={} harmed={} net={:.2f}% clean={} poisoned={} swap={} "
            "test={}", n, _f.cupHeal, _f.cupHarm, net, _f.lastClean, _f.lastPoisoned, swapped ? 1 : 0,
            _f.test ? 1 : 0));
        if (_hm)
            _hm->OnDrinkEnd(*this, n);
    }

    // ---- HK2 the Sons ----

    uint32 SummonSons(char const* why)
    {
        bool const heroic = RaidBossAI::Heroic();
        uint32 const count = SonsPerWave(heroic);
        std::vector<ZgHakkar::Circle> circles;
        if (BossMechanics::Pools::State const* s = Pools())
            for (BossMechanics::Pools::Pool const& p : s->pools)
                circles.push_back({ p.x, p.y, p.radius });
        std::vector<ZgHakkar::Vec2> const& spots = SonSpots();
        std::vector<std::size_t> const picks = PickSonSpots(spots, count, circles,
            [](uint32 n) { return n ? urand(0, n - 1) : 0u; });

        uint32 const wave = uint32(_f.waves.size());
        _f.waves.emplace_back();
        std::vector<Creature*> sons;
        for (std::size_t index : picks)
        {
            ZgHakkar::Vec2 const s = spots[index];
            Position spot = OnDeckFloor(s.x, s.y, *me);
            spot.SetOrientation(std::atan2(me->GetPositionY() - spot.GetPositionY(),
                me->GetPositionX() - spot.GetPositionX()));
            if (Creature* son = me->SummonCreature(NPC_SON, spot, TEMPSUMMON_CORPSE_TIMED_DESPAWN, 10000))
            {
                _f.waves[wave].push_back(son->GetGUID());
                sons.push_back(son);
            }
        }

        // The off tank's kill spots on clean floor first (section 7 #22 A, BM-Z3).
        uint32 parked = 0;
        if (_f.pools && !sons.empty())
        {
            BossMechanics::Pools::KillSpotRule rule;
            rule.Count(sons.size()).PoolRadius(Tune::kPoolRadiusYd).Band(Tune::kKillSpotNearYd, Tune::kKillSpotFarYd);
            for (ZgHakkar::Vec2 const& st : kStairHeads)
                rule.Avoid(BossMechanics::Geo::Vec3{ st.x, st.y, kDeckFloorZ });
            std::vector<Position> const killAt = Mechanic::PoolKillSpots(me, _f.pools, me->GetPosition(), rule);
            BossMechanics::Pools::KillSpotHold hold;
            hold.Radius(Tune::kKillSpotRadiusYd).Life(Ms(Tune::kKillSpotLifeMs)).Floor(Tune::kKillSpotFloorPct)
                .Tag(TAG_KILL_SPOT);
            for (std::size_t i = 0; i < sons.size() && i < killAt.size(); ++i)
                if (MechanicHandle h = Mechanic::PoolKillSpot(me, _f.pools, sons[i], killAt[i], hold,
                    &DeckSpotBounds()))
                {
                    _f.killSpots.push_back(h);
                    ++parked;
                }
        }
        LogCycle("sons", Acore::StringFormat("wave={} n={} of={} parked={} health={} why={} pools={} clean={:.0f}%",
            wave, sons.size(), count, parked, SonHealth(SonHealthNow(), Clamped()), why, _f.looks.size(), CleanPct()));
        if (_hm && !sons.empty())
            _hm->OnSonsSummoned(*this, sons, wave);
        return uint32(sons.size());
    }

    // Rule 17: the off tank first (a tank who is not his victim), then the nearest player on the deck.
    Unit* AddTarget(Creature* add)
    {
        Unit const* mainTank = me->GetVictim();
        Player* best = nullptr;
        Player* nearest = nullptr;
        for (Player* p : DeckPlayers())
        {
            if (!nearest || add->GetExactDist(p) < add->GetExactDist(nearest))
                nearest = p;
            if (p != mainTank && p->HasTankSpec() && (!best || add->GetExactDist(p) < add->GetExactDist(best)))
                best = p;
        }
        return best ? static_cast<Unit*>(best) : static_cast<Unit*>(nearest);
    }

    // ---- HK3 the pools' beat ----

    void PoolBeat()
    {
        if (!_f.pools)
            return;
        bool const heroic = RaidBossAI::Heroic();
        for (Player* p : DeckPlayers())
        {
            BossMechanics::Pools::Pool const* pool = Mechanic::PoolAt(me, _f.pools, p->GetPosition());
            if (!pool)
                continue;
            bool const good = BossMechanics::Pools::Good(*pool);
            me->CastSpell(p, SPELL_POOL_TICK, true);
            if (good)
                me->CastSpell(p, SPELL_POISONOUS_BLOOD, true);
            else if (heroic && !p->HasAura(SPELL_CORRUPTED_BLOOD, me->GetGUID()))
                Infect(p, Tune::kCorruptMs, "black-pool");
        }
        // HK2: a Son standing in a pool drinks it (ruling 135: 10% a second, not to full).
        for (Creature* son : Sons())
            if (Mechanic::PoolAt(me, _f.pools, son->GetPosition()) && son->GetHealth() < son->GetMaxHealth())
            {
                int32 bp = ClampBp(PctOf(son->GetMaxHealth(), Tune::kSonHealPctPerSecond));
                son->CastCustomSpell(son, SPELL_SON_DRINKS, &bp, nullptr, nullptr, true);
                ++_f.sonHeals;
            }
    }

    // The ledger's spoil callbacks (heroic HK4): the void disc and the emote, out of the registry's pass.
    void DrainQueue()
    {
        if (_queue->spoiled.empty())
            return;
        std::vector<std::pair<uint32, uint64>> spoiled;
        spoiled.swap(_queue->spoiled);
        for (auto const& [pool, raw] : spoiled)
            SpoilLook(pool, raw, "carrier");
    }

    void SpoilLook(uint32 pool, uint64 playerRaw, char const* why)
    {
        for (PoolLook& l : _f.looks)
            if (l.pool == pool && !l.spoiled)
            {
                l.spoiled = true;
                if (Creature* disc = me->GetMap()->GetCreature(l.disc))
                    disc->SetDisplayId(kDisplayPoolSpoiled, DiscScale(l.radius));
            }
        ++_f.poolsSpoiled;
        Player* by = playerRaw ? ObjectAccessor::GetPlayer(*me, ObjectGuid(playerRaw)) : nullptr;
        Talk(TEXT_SPOILED, by);
        LogCycle("spoiled", Acore::StringFormat("pool={} by={} why={} spoiled={}", pool,
            by ? by->GetName() : std::string("-"), why, _f.poolsSpoiled));
    }

    // ---- HK4 Corrupted Blood ----

    void Infect(Player* p, uint32 durationMs, char const* why)
    {
        me->CastSpell(p, SPELL_CORRUPTED_BLOOD, true);
        if (durationMs < Tune::kCorruptMs)
            if (Aura* aura = p->GetAura(SPELL_CORRUPTED_BLOOD, me->GetGUID()))
                aura->SetDuration(int32(durationMs));
        (void)why;
    }

    // A random pick of the deck's players (rule 14), carriers of `skipAura` left out when it is set.
    std::vector<Player*> PickDeck(uint32 count, uint32 skipAura)
    {
        std::vector<Player*> pool;
        for (Player* p : DeckPlayers())
            if (!skipAura || !p->HasAura(skipAura, me->GetGUID()))
                pool.push_back(p);
        Acore::Containers::RandomShuffle(pool);
        if (pool.size() > count)
            pool.resize(count);
        return pool;
    }

    uint32 Corrupt(char const* why)
    {
        std::vector<Player*> const picks = PickDeck(Targets(Tune::kCorruptPerK), SPELL_CORRUPTED_BLOOD);
        for (Player* p : picks)
            Infect(p, Tune::kCorruptMs, why);
        _f.corrupts += uint32(picks.size());
        if (!picks.empty())
            RefreshRunOut(FightMs());
        LogCycle("corrupted", Acore::StringFormat("n={} why={} total={}", picks.size(), why, _f.corrupts));
        return uint32(picks.size());
    }

    // Each beat: a carrier passes it to every player within the jump (the caught this beat pass it next beat).
    void CorruptJumps()
    {
        bool const heroic = RaidBossAI::Heroic();
        float const jumpYd = CorruptJumpYd(heroic);
        std::vector<Player*> const deck = DeckPlayers();
        std::vector<Player*> carriers;
        std::vector<Player*> healthy;
        for (Player* p : deck)
            (p->HasAura(SPELL_CORRUPTED_BLOOD, me->GetGUID()) ? carriers : healthy).push_back(p);
        if (carriers.empty())
            return;
        uint32 caught = 0;
        for (Player* c : carriers)
        {
            Aura* own = c->GetAura(SPELL_CORRUPTED_BLOOD, me->GetGUID());
            uint32 const left = own ? uint32(std::max(own->GetDuration(), 0)) : 0;
            bool passed = false;
            for (Player*& h : healthy)
            {
                if (!h || c->GetExactDist2d(h) > jumpYd
                    || std::fabs(c->GetPositionZ() - h->GetPositionZ()) > Tune::kCorruptJumpZYd)
                    continue;
                Infect(h, CaughtDurationMs(heroic, left), "jump");
                h = nullptr;
                passed = true;
                ++caught;
            }
            if (passed && CarrierRestarts(heroic) && own)
                own->SetDuration(int32(Tune::kCorruptMs));
        }
        if (caught)
        {
            _f.jumps += caught;
            RaidBossAI::Log("corrupted", Acore::StringFormat("jumped n={} carriers={} total={}", caught,
                carriers.size() + caught, _f.jumps));
        }
    }

    // The bots' RunOut on every carrier (the aura keys the carriers: the Barthilas pattern), while any carries it.
    void RefreshRunOut(uint32 now)
    {
        _f.runOutAt = now + Tune::kCorruptRunOutEveryMs;
        bool any = false;
        for (Player* p : DeckPlayers())
            if (p->HasAura(SPELL_CORRUPTED_BLOOD, me->GetGUID()))
            {
                any = true;
                break;
            }
        if (_f.runOut)
        {
            Mechanic::Cancel(me, _f.runOut);
            _f.runOut = MechanicHandle();
        }
        if (!any)
            return;
        float const keepOut = CorruptJumpYd(RaidBossAI::Heroic()) + Tune::kCorruptKeepOutSlackYd;
        MechanicRef ref = Mechanic::RunOut(me, nullptr, keepOut, Ms(Tune::kCorruptRunOutWarnMs));
        if (ref.IsValid())
        {
            ref.SelfTrigger(SPELL_CORRUPTED_BLOOD, 1).NoTelegraph().Within(DeckSpotBounds()).Tag(TAG_CORRUPTED);
            _f.runOut = ref.Handle();
        }
    }

    // ---- HK5 the pledge, HK6 Soul Flay, HK7 Dread ----

    uint32 Pledge(char const* why)
    {
        std::vector<Player*> const picks = PickDeck(Targets(Tune::kPledgePerK), SPELL_FAVOR);
        for (Player* p : picks)
        {
            Talk(TEXT_PLEDGE, p);
            me->CastSpell(p, SPELL_FAVOR, true);
        }
        _f.pledges += uint32(picks.size());
        LogCycle("pledge", Acore::StringFormat("n={} why={} frenzy={}", picks.size(), why,
            DungeonKit::Stacks(me, SPELL_BLOOD_FRENZY)));
        return uint32(picks.size());
    }

    bool SoulFlay(char const* why)
    {
        Unit* victim = me->GetVictim();
        if (!victim || !victim->IsPlayer())
            return false;
        uint32 const stacks = DungeonKit::AddStacks(victim, SPELL_SOUL_FLAY, 1, me, Tune::kSoulFlayMaxStacks);
        if (stacks >= 6 || std::string(why) == "test")
            RaidBossAI::Log("soul-flay", Acore::StringFormat("tank={} stacks={} why={}", victim->GetName(), stacks,
                why));
        return true;
    }

    uint32 Dread(char const* why)
    {
        std::vector<Player*> const deck = DeckPlayers();
        if (deck.empty())
            return 0;
        Talk(TEXT_DREAD);
        for (Player* p : deck)
            me->CastSpell(p, SPELL_DREAD, true);
        ++_f.dreads;
        LogCycle("dread", Acore::StringFormat("n={} why={}", deck.size(), why));
        return uint32(deck.size());
    }

    FightState _f;
    std::unique_ptr<HakkarHardMode> _hm;
    std::shared_ptr<HitQueue> _queue;
    uint32 _serial = 0;
    DungeonKit::ArenaGuard _arena;
};

// ---- the Sons (npc_zg_hakkar_son) ----------------------------------------------------------------------------------

struct npc_zg_hakkar_son : public ScriptedAI
{
    explicit npc_zg_hakkar_son(Creature* creature) : ScriptedAI(creature) { }

    void DamageTaken(Unit* attacker, uint32& damage, DamageEffectType /*type*/, SpellSchoolMask /*mask*/) override
    {
        if (boss_hakkar_rework* boss = boss_hakkar_rework::InInstanceOf(me))
            boss->SonDamageTaken(me, attacker, damage);
    }

    void UpdateAI(uint32 /*diff*/) override
    {
        if (!UpdateVictim())
            return;
        DoMeleeAttackIfReady();
    }
};

// ---- `.dbtest zg hakkar <subcommand>` ------------------------------------------------------------------------------

namespace
{
    boss_hakkar_rework* FindAI(ChatHandler* handler)
    {
        Creature* boss = ZgTest::FindBoss(handler, kEntry);
        boss_hakkar_rework* ai = boss_hakkar_rework::Of(boss);
        if (boss && !ai)
            handler->SendErrorMessage("hakkar: not on boss_hakkar_rework (wave 2 unbound?)");
        return ai;
    }

    bool FireMech(ChatHandler* handler, bool (boss_hakkar_rework::*fire)(), char const* what)
    {
        boss_hakkar_rework* ai = FindAI(handler);
        if (!ai)
            return false;
        if (!(ai->*fire)())
        {
            handler->SendErrorMessage("hakkar {}: refused (not fighting, drinking, normal for a heroic mechanic, or "
                "nobody to target)", what);
            return false;
        }
        handler->PSendSysMessage("hakkar {}: fired", what);
        return true;
    }

    bool FireAt(ChatHandler* handler, bool (boss_hakkar_rework::*fire)(Player*), char const* what)
    {
        boss_hakkar_rework* ai = FindAI(handler);
        if (!ai)
            return false;
        Player* at = handler->getSelectedPlayerOrSelf();
        if (!(ai->*fire)(at))
        {
            handler->SendErrorMessage("hakkar {}: refused (not fighting, no ledger, or no pool there)", what);
            return false;
        }
        handler->PSendSysMessage("hakkar {}: done at {}", what, at ? at->GetName() : std::string("-"));
        return true;
    }

    bool HandleInfo(ChatHandler* handler)
    {
        return ZgTest::ShowBossInfo(handler, kEntry, kSlot);
    }

    bool HandleState(ChatHandler* handler)
    {
        boss_hakkar_rework* ai = FindAI(handler);
        if (!ai)
            return false;
        ai->PrintState(handler);
        return true;
    }

    bool HandleDrink(ChatHandler* handler) { return FireMech(handler, &boss_hakkar_rework::TestDrink, "drink"); }
    bool HandleTenth(ChatHandler* handler) { return FireMech(handler, &boss_hakkar_rework::TestTenth, "tenth"); }
    bool HandleSons(ChatHandler* handler) { return FireMech(handler, &boss_hakkar_rework::TestSons, "sons"); }
    bool HandleCorrupt(ChatHandler* handler)
    {
        return FireMech(handler, &boss_hakkar_rework::TestCorrupt, "corrupt");
    }
    bool HandlePledge(ChatHandler* handler) { return FireMech(handler, &boss_hakkar_rework::TestPledge, "pledge"); }
    bool HandleDread(ChatHandler* handler) { return FireMech(handler, &boss_hakkar_rework::TestDread, "dread"); }
    bool HandleFlay(ChatHandler* handler) { return FireMech(handler, &boss_hakkar_rework::TestFlay, "flay"); }
    bool HandlePool(ChatHandler* handler) { return FireAt(handler, &boss_hakkar_rework::TestPool, "pool"); }
    bool HandleSpoil(ChatHandler* handler) { return FireAt(handler, &boss_hakkar_rework::TestSpoil, "spoil"); }

    ChatCommandTable const& HakkarTestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info", HandleInfo, SEC_GAMEMASTER, Console::No },
            { "state", HandleState, SEC_GAMEMASTER, Console::No },
            { "drink", HandleDrink, SEC_GAMEMASTER, Console::No },
            { "tenth", HandleTenth, SEC_GAMEMASTER, Console::No },
            { "sons", HandleSons, SEC_GAMEMASTER, Console::No },
            { "corrupt", HandleCorrupt, SEC_GAMEMASTER, Console::No },
            { "pledge", HandlePledge, SEC_GAMEMASTER, Console::No },
            { "dread", HandleDread, SEC_GAMEMASTER, Console::No },
            { "flay", HandleFlay, SEC_GAMEMASTER, Console::No },
            { "pool", HandlePool, SEC_GAMEMASTER, Console::No },
            { "spoil", HandleSpoil, SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_hakkar_rework()
{
    if (kWave2Bound)
        RegisterDungeonReworkCreatureAI(boss_hakkar_rework, ZulGurubRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_zg_hakkar_son, ZulGurubRework::kInstanceScriptName);
    ZgTest::RegisterBoss(kKey, HakkarTestCommands());
}
