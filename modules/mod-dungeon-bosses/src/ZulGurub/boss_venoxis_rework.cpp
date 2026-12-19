/*
 * mod-dungeon-bosses, Zul'Gurub D2: High Priest Venoxis (boss_venoxis_rework; creature 14507), Serenity and Venom
 * (SPEC docs/dungeons/zul-gurub-rework.md "## High Priest Venoxis", VX1-VX14, rulings 40-54; HANDOFF section 3.7.2,
 * section 7 #23 B, #28 A, Df-30). The raid boss frame (DungeonKit::RaidBossAI) owns the count, the health per player,
 * the test knobs, the pull and kill lines, the loot count and the one end order; this file runs his fight. Every number
 * is VenoxisLogic.h's.
 *
 *   VX1  Venom            his stacking Poison on the raid (2% every 3 s a stack, never fades; poison removal takes 2
 *                         stacks: spell_zg_venoxis_venom); every stack is his (one aura per player, AddVenom)
 *   VX2  Venom Spit       every 10 s on 2 per 5 players: 20% and 3 Venom (the snake: 1)
 *   VX3  Holy Nova        to 30%: a 3 s bar every 30 s, 12 yd on him: 25% (H 40%) Holy, every stack gone, and he heals
 *                         5% (H 15%) times the share of the raid inside; adds inside heal too. Bots: a Stack on him
 *                         for 4 or more Venom, a Zone for the rest (healers and damage; the tank stays)
 *   VX4  Poison Cloud     to 30%: every 15 s (H 10) on a random player's spot nudged up to 6 yd off the clouds down
 *                         (section 7 #23 B); a 2 s marker; 6 yd, never fades: 10% and 1 Venom a second (one ZoneSet)
 *   VX5  Holy Fire        to 30%: every 20 s a random player is marked 5 s (raid emote, glow, a carried 8 yd circle
 *                         with a drop rule onto the clouds), then the circle locks to a point (BM decision 7) and lands
 *                         1.5 s later: 50% Holy; every cloud it touches burns away
 *   VX6  the snake        at 30%: "Let the coils of hate unfurl!", the stock form without its +75%; no threat wipe,
 *                         no cleanse; clouds, fires, Novas and Renew stop
 *   VX7  Poison Nova      every 15 s (H 10) from the change: 10% and 1 Venom to everyone fighting
 *   VX8  Caustic Fire     every 20 s from the change on 1 player (H 1 per 10): 8% a second for 8 s, no dispel; a pool
 *                         (a cloud that never fades) where they stand at its end (spell_zg_venoxis_caustic_fire)
 *   VX9  Consecrated (H)  where a Holy Fire burned a cloud: 10 s of holy ground, 20% Holy and 1 Venom off a second
 *   VX10 Venom spills (H) a dead player leaves a cloud and their stacks jump to everyone within 10 yd
 *   VX14 hard enrage      6:30 (the hard mode's hook: 8:30): +300% damage done
 *   Adds                  Razzashi Cobras 1 per 5 at the pull (60,000 flat; Df-30: the four stock spawns go); Parasitic
 *                         Serpents 1 per 5 every 30 s as the snake (15,000 flat); both bite for 1 Venom and go to the
 *                         off tank first (rule 17), who pens them at stock cobra 52323's spot, out of the Nova
 *   Renew                 to 30%: every 30 s, 3% of his health over 15 s, Magic (a purge entry); Thrash 3391 stock
 *
 * The hard mode (D2H, Serenity) fights on this AI through VenoxisFight.h. `.dbtest zg venoxis <subcommand>` fires one
 * mechanic now (the table at the end). Bots: the descriptor (Venom on the dispel list, most stacks first; Renew on the
 * purge list; cobras and serpents before him, the off tank's), the tank's park on the best disc and the pen.
 *
 * Mirrored stock code (AGENTS.md credit rule): the transform at a health threshold with the stock yells, Thrash on its
 * 10-20 s clock and the death that takes the snake form off are src/server/scripts/EasternKingdoms/ZulGurub/
 * boss_venoxis.cpp's behavior (git blame -w: KJack, Yehonal, Ragelezz, Kargatum, Francesco Borzi, Kitzunu,
 * Winfidonarleyan, Nicolas Lebacq, Maelthyr; AzerothCore), rewritten on the raid frame. Nothing else is mirrored.
 */

#include "Chat.h"
#include "ChatCommand.h"
#include "Creature.h"
#include "CreatureScript.h"
#include "DungeonKit.h"
#include "DungeonKitArena.h"
#include "ArenaGuard.h"
#include "DungeonKitRaid.h"
#include "InstanceScript.h"
#include "Map.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "PlayerScript.h"
#include "Random.h"
#include "ScriptedCreature.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include "VenoxisFight.h"
#include "VenoxisLogic.h"
#include "ZulGurubKit.h"
#include "ZulGurubRework.h"
#include "ZulGurubTestCommand.h"
#include <algorithm>
#include <limits>
#include <memory>
#include <string>
#include <utility>
#include <vector>

using namespace Acore::ChatCommands;
using namespace ZulGurubRework;
using namespace ZgVenoxis;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;

// ---- the hard mode's registration (VenoxisFight.h) -----------------------------------------------------------------

namespace
{
    struct HardModeRegistration
    {
        VenoxisHardModeFactory factory;
        uint32 healthPerPlayer = 0;
    };

    HardModeRegistration& Registration()
    {
        static HardModeRegistration registration;
        return registration;
    }
}

namespace ZgVenoxis
{
    void RegisterVenoxisHardMode(VenoxisHardModeFactory factory, uint32 healthPerPlayer)
    {
        Registration().factory = std::move(factory);
        Registration().healthPerPlayer = healthPerPlayer;
    }

    bool HasVenoxisHardMode()
    {
        return static_cast<bool>(Registration().factory);
    }

    uint32 VenoxisHardModeHealthPerPlayer()
    {
        return HasVenoxisHardMode() ? Registration().healthPerPlayer : 0;
    }

    std::unique_ptr<VenoxisHardMode> CreateVenoxisHardMode(Creature* boss)
    {
        return HasVenoxisHardMode() ? Registration().factory(boss) : nullptr;
    }
}

namespace
{
    uint32 constexpr kNever = std::numeric_limits<uint32>::max();
    // The raid's loot (WP L-1): max(1, floor(held / 5)) distinct items of this pool at OnKill, the Normal pool or the
    // Heroic pool (reference_loot_template; apps/dbc-tools/source/items/zul_gurub_loot.py).
    uint32 constexpr kLootListNormal = 1700904;
    uint32 constexpr kLootListHeroic = 1700905;
    // The Nova's bar is a named cast with InterruptFlags 0, started with the flag that skips the school lockout (the
    // world bosses' section 3.2.10 rule): a kick never stops it, a locked Holy school never refuses it.
    TriggerCastFlags constexpr kBarCastFlags = TRIGGERED_IGNORE_GCD;
    uint8 constexpr kSchoolHoly = 1;
    uint8 constexpr kSchoolNature = 3;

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

    char const* PhaseName(Phase phase)
    {
        return phase == Phase::Snake ? "snake" : "priest";
    }

    // The shelf (NM 2): the arena circle on the best disc with its z band. The bots' bounds, the leash, the floor
    // check of every spot the script picks.
    BossMechanics::SpotBounds const& Shelf()
    {
        static BossMechanics::SpotBounds const bounds = BossMechanics::SpotBounds().Circle(
            Position(kBestDisc.x, kBestDisc.y, kShelfFloorZ), kShelfRadiusYd, kShelfZMin, kShelfZMax);
        return bounds;
    }

    DungeonKit::Arena ShelfArena()
    {
        return DungeonKit::Arena(DungeonKit::ArenaRegion::Circle(DungeonKit::Vec2{ kBestDisc.x, kBestDisc.y },
            kShelfRadiusYd, kShelfZMin, kShelfZMax));
    }

    // What the registry's callbacks hand the update (RB-19: never act inside a resolve callback; guids only).
    struct HitQueue
    {
        uint32 fight = 0;
        std::vector<ObjectGuid> cloudHits;
    };

    struct Cloud
    {
        uint32 id = 0;              // ours, stable across a resize
        uint32 circle = 0;          // the ZoneSet circle
        Position at;
        float radius = Tune::kCloudRadiusYd;
        bool pool = false;
        uint32 bornMs = 0;          // live (the marker over) at this fight time
        bool looked = false;        // its stalker stands
        ObjectGuid stalker;
    };

    struct Ground
    {
        uint32 circle = 0;
        Position at;
        float radius = Tune::kCloudRadiusYd;
        uint32 endsMs = 0;
        ObjectGuid stalker;
    };

    struct Fire
    {
        ObjectGuid target;
        MechanicHandle carried;
        MechanicHandle landing;
        Position at;
        uint32 lockAt = 0;
        uint32 landAt = 0;
        bool locked = false;
    };

    struct Caustic
    {
        ObjectGuid target;
        MechanicHandle run;
    };

    // Everything one fight owns (RB-1: reset as one value at the pull and at the end; nothing is saved, RB-2).
    struct FightState
    {
        Phase phase = Phase::Priest;
        uint32 holdUntil = 0;

        uint32 spitAt = Tune::kSpitFirstMs;
        uint32 novaAt = Tune::kNovaFirstMs;         // the next Nova bar (nominal)
        uint32 novaEndsAt = kNever;                 // the bar running ends here
        uint32 cloudNominal = Tune::kCloudFirstMs;  // the cloud cadence's nominal time
        uint32 cloudAt = Tune::kCloudFirstMs;       // ... slipped off the Nova (rule 23)
        uint32 fireNominal = Tune::kFireFirstMs;
        uint32 fireAt = Tune::kFireFirstMs;
        uint32 renewAt = Tune::kRenewFirstMs;
        uint32 thrashAt = Tune::kThrashFirstMs;
        uint32 poisonNovaAt = kNever;
        uint32 poisonNovaEvery = Tune::kPoisonNovaEveryMs;
        uint32 causticAt = kNever;
        uint32 serpentAt = kNever;
        uint32 enrageAt = Tune::kEnrageMs;
        bool enraged = false;
        uint32 parkAt = 0;
        // The bot tank's park (VenoxisFight::SetTankSpot): the best disc; nullopt parks nobody.
        std::optional<Position> tankSpot = Position(kBestDisc.x, kBestDisc.y, kShelfFloorZ);

        MechanicHandle cloudSet;
        MechanicHandle groundSet;
        MechanicHandle novaStack;
        MechanicHandle novaOut;
        std::vector<MechanicHandle> parks;
        std::vector<MechanicHandle> tracked;
        std::vector<ObjectGuid> trackedSummons;

        std::vector<Cloud> clouds;
        std::vector<Ground> grounds;
        std::vector<Fire> fires;
        std::vector<Caustic> caustics;
        uint32 nextCloudId = 1;

        // counts (the kill line, `.dbtest zg venoxis state`; SIM and the clears read the per-mechanic lines)
        uint32 spits = 0;
        uint32 novas = 0;
        uint32 novaInside = 0;
        uint32 novaCleared = 0;
        uint32 novaHealed = 0;
        uint32 cloudsLaid = 0;
        uint32 cloudsNudged = 0;
        uint32 fireCount = 0;
        uint32 cloudsBurned = 0;
        uint32 poisonNovas = 0;
        uint32 causticCount = 0;
        uint32 pools = 0;
        uint32 serpentPacks = 0;
        uint32 spills = 0;
        uint32 cobras = 0;
        uint32 renews = 0;
        uint32 snakeAtMs = 0;
    };

    // The players of a fight's flat counts (rule 14) and the Holy Nova's inside test.
    bool OnShelfZ(float z)
    {
        return z >= kShelfZMin && z <= kShelfZMax;
    }
}

struct boss_venoxis_rework : public DungeonKit::RaidBossAI, public VenoxisFight
{
    explicit boss_venoxis_rework(Creature* creature)
        : RaidBossAI(creature, kSlot, MakeSpec()), _queue(std::make_shared<HitQueue>())
    {
        // BR-VJ ruling 1: the nobody-inside evade counts the room below the shelf to its entrance (normal and heroic).
        DungeonKit::ArenaGuardOptions leash = DungeonKit::LeashPreset("zg venoxis arena");
        leash.noTargetInsideArena = LeashRoomArena();
        leash.bossLeashArena = LeashRoomArena();                // ruling 1 again: run tr-20261207-081100-1 had him
                                                                // chase onto the room floor (z 34.2) and evade at 100%
        leash.noTargetInsideZoneName = "shelf+room";
        _arena.Configure(ShelfArena(), std::move(leash));
    }

    static DungeonKit::RaidBossSpec MakeSpec()
    {
        DungeonKit::RaidBossSpec spec;
        spec.dungeon = kLogDungeon;
        spec.key = kKey;
        spec.healthPerPlayer = Tune::kHealthPerPlayer;
        spec.heroicHealthPerPlayer = Tune::kHeroicHealthPerPlayer;
        // The players' auras of the fight (stripped map-wide at its end by the frame).
        spec.fightAuras = { SPELL_VENOM, SPELL_HOLY_FIRE_MARK, SPELL_CAUSTIC_FIRE };
        return spec;
    }

    static boss_venoxis_rework* Of(Unit* unit)
    {
        Creature* c = unit ? unit->ToCreature() : nullptr;
        if (!c || c->GetEntry() != kEntry || !c->IsAIEnabled)
            return nullptr;
        return dynamic_cast<boss_venoxis_rework*>(c->AI());
    }

    // The fighting Venoxis of `obj`'s instance (his slot's guid), else nullptr.
    static boss_venoxis_rework* InInstanceOf(WorldObject* obj)
    {
        InstanceScript* instance = obj ? ZulGurubKit::ZgInstance(obj) : nullptr;
        if (!instance)
            return nullptr;
        Creature* boss = ObjectAccessor::GetCreature(*obj, instance->GetGuidData(kSlot));
        boss_venoxis_rework* ai = Of(boss);
        return ai && ai->InFight() ? ai : nullptr;
    }

    // Df-8, rule 32: the offering latched by the instance at this pull (heroic only; the frame ANDs it with heroic).
    bool IsHardModePull() const override
    {
        return ZulGurubKit::IsHardModePull(me, kSlot);
    }

    uint32 HealthPerPlayer() const override
    {
        if (HardMode() && VenoxisHardModeHealthPerPlayer())
            return VenoxisHardModeHealthPerPlayer();
        return RaidBossAI::HealthPerPlayer();
    }

    // ---- VenoxisFight ----------------------------------------------------------------------------------------------

    Creature* Venoxis() override { return me; }
    bool Heroic() const override { return RaidBossAI::Heroic(); }
    VenoxisHardMode* ActiveHardMode() override { return InFight() ? _hm.get() : nullptr; }
    uint32 FightMs() const override { return RaidBossAI::FightMs(); }
    uint32 Held() const override { return RaidBossAI::Held(); }
    uint32 Targets(uint32 perK) const override { return RaidBossAI::Targets(perK); }
    Phase CurrentPhase() const override { return _f.phase; }
    BossMechanics::SpotBounds const& ShelfBounds() const override { return Shelf(); }

    std::vector<Player*> FightPlayers() override
    {
        std::vector<Player*> out;
        for (auto const& ref : me->GetMap()->GetPlayers())
        {
            Player* p = ref.GetSource();
            if (!p || !p->IsInWorld() || !p->IsAlive() || p->IsGameMaster())
                continue;
            if (me->GetExactDist2d(p) > Tune::kFightRangeYd
                || std::fabs(p->GetPositionZ() - me->GetPositionZ()) > Tune::kFightZToleranceYd)
                continue;
            out.push_back(p);
        }
        return out;
    }

    uint32 VenomOf(Unit const* target) const override
    {
        return DungeonKit::Stacks(target, SPELL_VENOM, me->GetGUID());
    }

    uint32 AddVenom(Unit* target, int32 delta, char const* why) override
    {
        if (!target || !target->IsPlayer() || !target->IsAlive() || !delta)
            return VenomOf(target);
        uint32 const before = VenomOf(target);
        uint32 const after = DungeonKit::AddStacks(target, SPELL_VENOM, delta, me, Tune::kVenomMaxStacks);
        if (after >= Tune::kVenomBotStackAt * 2 && before < Tune::kVenomBotStackAt * 2)
            Log("venom", Acore::StringFormat("high player={} stacks={} why={}", target->GetName(), after, why));
        return after;
    }

    uint32 ClearVenom(Unit* target, char const* why) override
    {
        uint32 const had = VenomOf(target);
        if (had)
            target->RemoveAurasDueToSpell(SPELL_VENOM, me->GetGUID());
        (void)why;
        return had;
    }

    std::vector<CloudView> Clouds() const override
    {
        std::vector<CloudView> out;
        out.reserve(_f.clouds.size());
        for (Cloud const& c : _f.clouds)
            out.push_back({ c.id, c.at, c.radius, c.pool, c.bornMs, c.stalker });
        return out;
    }

    uint32 AddCloud(Position const& at, float radius, bool pool, char const* why) override
    {
        return LayCloud(at, radius, pool, 0, why);
    }

    bool ResizeCloud(uint32 cloudId, float radius) override
    {
        Cloud* cloud = FindCloud(cloudId);
        if (!cloud || radius < BossMechanics::ZoneSets::kMinRadiusYd || !_f.cloudSet)
            return false;
        uint32 const now = FightMs();
        uint32 const warn = cloud->bornMs > now ? cloud->bornMs - now : 0;
        Mechanic::ZoneSetRemove(me, _f.cloudSet, cloud->circle);
        cloud->circle = Mechanic::ZoneSetAdd(me, _f.cloudSet, cloud->at, radius, Ms(warn));
        cloud->radius = radius;
        return cloud->circle != 0;
    }

    bool RemoveCloud(uint32 cloudId, char const* why) override
    {
        auto it = std::find_if(_f.clouds.begin(), _f.clouds.end(),
            [cloudId](Cloud const& c) { return c.id == cloudId; });
        if (it == _f.clouds.end())
            return false;
        DropCloud(*it);
        Log("cloud", Acore::StringFormat("removed id={} why={}", cloudId, why));
        _f.clouds.erase(it);
        return true;
    }

    uint32 BurnCloudsTouching(Position const& at, float radius, char const* why) override
    {
        std::vector<CloudCircle> circles;
        circles.reserve(_f.clouds.size());
        uint32 const now = FightMs();
        for (Cloud const& c : _f.clouds)
            circles.push_back({ c.at.GetPositionX(), c.at.GetPositionY(), c.radius });
        std::vector<std::size_t> const touched = CloudsTouched(at.GetPositionX(), at.GetPositionY(), radius, circles);
        if (touched.empty())
            return 0;
        std::vector<Cloud> burned;
        for (std::size_t i = touched.size(); i-- > 0;)
        {
            std::size_t const index = touched[i];
            burned.push_back(_f.clouds[index]);
            DropCloud(_f.clouds[index]);
            _f.clouds.erase(_f.clouds.begin() + std::ptrdiff_t(index));
        }
        _f.cloudsBurned += uint32(burned.size());
        // VX9 (heroic): the floor stays lit where each one was.
        if (RaidBossAI::Heroic())
            for (Cloud const& c : burned)
                Consecrate(c.at, c.radius, now);
        LogCycle("cloud", Acore::StringFormat("burned n={} left={} why={}", burned.size(), _f.clouds.size(), why));
        return uint32(burned.size());
    }

    uint32 HealByShare(float maxPct, uint32 inside, char const* why) override
    {
        float const pct = ShareHealPct(maxPct, inside, Held());
        uint32 const heal = HealPoints(me->GetMaxHealth(), pct);
        if (heal)
        {
            int32 const bp = int32(std::min<uint32>(heal, uint32(std::numeric_limits<int32>::max())));
            me->CastCustomSpell(me, SPELL_HOLY_NOVA_HEAL, &bp, nullptr, nullptr, true);
        }
        Log("heal", Acore::StringFormat("inside={} held={} pct={:.2f} heal={} why={}", inside, Held(), pct, heal, why));
        return heal;
    }

    void SummonSerpents(Position const& at, uint32 count, char const* why) override
    {
        float constexpr kTwoPi = 6.28318530718f;
        uint32 placed = 0;
        for (uint32 i = 0; i < count; ++i)
        {
            float const a = kTwoPi * float(i) / float(std::max<uint32>(count, 1)) + float(rand_norm()) * 0.5f;
            Position spot = OnShelf(at.GetPositionX() + Tune::kSerpentSpawnYd * std::cos(a),
                at.GetPositionY() + Tune::kSerpentSpawnYd * std::sin(a), at);
            spot.SetOrientation(a);
            if (me->SummonCreature(NPC_SERPENT, spot, TEMPSUMMON_CORPSE_TIMED_DESPAWN, 5000))
                ++placed;
        }
        ++_f.serpentPacks;
        LogCycle("serpents", Acore::StringFormat("pack n={} placed={} why={}", count, placed, why));
    }

    void SetPoisonNovaEveryMs(uint32 ms) override
    {
        _f.poisonNovaEvery = std::max<uint32>(ms, Tune::kRetryMs);
        if (_f.poisonNovaAt != kNever)
            _f.poisonNovaAt = std::min(_f.poisonNovaAt, FightMs() + _f.poisonNovaEvery);
    }

    uint32 PoisonNovaEveryMs() const override { return _f.poisonNovaEvery; }
    void HoldKit(uint32 untilMs) override { _f.holdUntil = std::max(_f.holdUntil, untilMs); }
    void Track(MechanicHandle handle) override { if (handle) _f.tracked.push_back(handle); }
    void TrackSummon(Creature* summon) override { if (summon) _f.trackedSummons.push_back(summon->GetGUID()); }

    void SetTankSpot(std::optional<Position> spot) override
    {
        _f.tankSpot = spot;
        _f.parkAt = 0;      // renewed at the next beat
        Log("tank-spot", spot ? Acore::StringFormat("x={:.1f} y={:.1f}", spot->GetPositionX(), spot->GetPositionY())
            : std::string("none"));
    }

    void RefreshDescriptor() override
    {
        BossMechanics::Descriptor d;
        // VX1: Venom is the healers' poison removal, the most stacks first (SPEC "Bots").
        d.dispels.push_back(BossMechanics::DispelEntry(SPELL_VENOM, 2).MostStacksFirst(SPELL_VENOM));
        // Renew: the purge reward.
        d.purges.emplace_back(kEntry, SPELL_RENEW, 1);
        // Cobras and serpents die first; the off tank picks them up and pens them (rule 17).
        d.targets.emplace_back(uint32(NPC_COBRA), int8(1), BossMechanics::Who::Dps);
        d.targets.emplace_back(uint32(NPC_COBRA), int8(2), BossMechanics::Who::AssistTank);
        d.targets.emplace_back(uint32(NPC_SERPENT), int8(1), BossMechanics::Who::Dps);
        d.targets.emplace_back(uint32(NPC_SERPENT), int8(2), BossMechanics::Who::AssistTank);
        if (_hm)
            _hm->ConfigureDescriptor(*this, d);
        Mechanic::Describe(me, std::move(d));
    }

    void Say(uint8 group, WorldObject const* target = nullptr) override { Talk(group, target); }

    void Log(char const* mechanic, std::string const& detail = {}) override
    {
        RaidBossAI::Log(mechanic, detail);
    }

    // ---- the scripts' calls ----------------------------------------------------------------------------------------

    // VX2 and the bites land (SpellHitTarget; the adds' AI).
    void SpellHitTarget(Unit* target, SpellInfo const* spell) override
    {
        if (!spell || !target || !InFight())
            return;
        if (spell->Id == SPELL_VENOM_SPIT)
            AddVenom(target, int32(SpitVenom(_f.phase)), "spit");
    }

    void BiteLanded(Unit* target)
    {
        if (InFight())
            AddVenom(target, 1, "bite");
    }

    // VX8: a Caustic Fire ran out (or its carrier died): a pool where they stand.
    void CausticEnded(Unit* target, bool died)
    {
        if (!InFight() || !target)
            return;
        for (auto it = _f.caustics.begin(); it != _f.caustics.end();)
        {
            if (it->target == target->GetGUID())
            {
                if (it->run)
                    Mechanic::Cancel(me, it->run);
                it = _f.caustics.erase(it);
            }
            else
                ++it;
        }
        // A heroic carrier's death lays the spill's cloud on that spot already (PlayerDied): one cloud, not two
        // (R-PRI-A n5).
        if (died && RaidBossAI::Heroic() && me->GetExactDist2d(target) <= Tune::kFightRangeYd)
            return;
        Position const at = OnShelf(target->GetPositionX(), target->GetPositionY(), *me);
        LayCloud(at, Tune::kCloudRadiusYd, true, 0, died ? "caustic-death" : "caustic");
        ++_f.pools;
    }

    // VX10 (heroic): a dead player's stacks jump to everyone within 10 yd (spell_zg_venoxis_venom, at the death).
    void VenomSpill(Unit* dead, uint32 stacks)
    {
        if (!InFight() || !RaidBossAI::Heroic() || !dead || !stacks)
            return;
        uint32 hit = 0;
        for (Player* p : FightPlayers())
            if (p != dead && p->GetExactDist2d(dead) <= Tune::kSpillRadiusYd)
            {
                AddVenom(p, int32(stacks), "spill");
                ++hit;
            }
        Log("spill", Acore::StringFormat("player={} stacks={} jumped_to={}", dead->GetName(), stacks, hit));
    }

    // VX10 (heroic): a dead player leaves a cloud (the PlayerScript).
    void PlayerDied(Player* player)
    {
        if (!InFight() || !RaidBossAI::Heroic() || !player || me->GetExactDist2d(player) > Tune::kFightRangeYd)
            return;
        Position const at = OnShelf(player->GetPositionX(), player->GetPositionY(), *player);
        uint32 const id = LayCloud(at, Tune::kCloudRadiusYd, true, 0, "spill");
        ++_f.spills;
        if (Cloud* c = FindCloud(id))
            if (Creature* stalker = me->GetMap()->GetCreature(c->stalker))
                stalker->CastSpell(stalker, SPELL_VENOM_SPILL, true);
    }

    // ---- `.dbtest zg venoxis <mechanic>` ---------------------------------------------------------------------------

    bool TestSpit() { return InFight() && (VenomSpit(), true); }
    bool TestNova() { return InFight() && _f.phase == Phase::Priest && StartNova(FightMs(), true); }
    bool TestCloud() { return InFight() && SpitCloud("test"); }
    bool TestFire() { return InFight() && StartFire(FightMs()); }
    bool TestSnake() { return InFight() && _f.phase == Phase::Priest && (ChangeToSnake("test"), true); }
    bool TestPoisonNova() { return InFight() && (PoisonNova(), true); }
    bool TestCaustic() { return InFight() && (CausticFire(), true); }
    bool TestSerpents()
    {
        if (!InFight())
            return false;
        SummonSerpents(*me, SerpentCount(Clamped()), "test");
        return true;
    }
    bool TestEnrage() { return InFight() && !_f.enraged && (HardEnrage(), true); }

    void PrintState(ChatHandler* handler)
    {
        uint32 const now = FightMs();
        handler->PSendSysMessage("venoxis: {} fight {}s phase {} held {} heroic {} hardmode {} hp {:.1f}%",
            InFight() ? "in" : "out of", now / 1000, PhaseName(_f.phase), Held(), RaidBossAI::Heroic() ? 1 : 0,
            HardMode() ? 1 : 0, me->GetHealthPct());
        handler->PSendSysMessage("venoxis: spit {} nova {} (bar {}) cloud {} fire {} renew {} poison nova {} (every "
            "{}s) caustic {} serpents {} enrage {}", Until(_f.spitAt, now), Until(_f.novaAt, now),
            Until(_f.novaEndsAt, now), Until(_f.cloudAt, now), Until(_f.fireAt, now), Until(_f.renewAt, now),
            Until(_f.poisonNovaAt, now), _f.poisonNovaEvery / 1000, Until(_f.causticAt, now),
            Until(_f.serpentAt, now), _f.enraged ? std::string("on") : Until(_f.enrageAt, now));
        handler->PSendSysMessage("venoxis: clouds {} (pools {}), holy ground {}, fires live {}, caustics live {}; laid "
            "{} nudged {} burned {}", _f.clouds.size(), CountPools(), _f.grounds.size(), _f.fires.size(),
            _f.caustics.size(), _f.cloudsLaid, _f.cloudsNudged, _f.cloudsBurned);
        handler->PSendSysMessage("venoxis: spits {} novas {} (inside {}, cleared {}, healed {}) fires {} poison novas "
            "{} caustic {} serpent packs {} spills {} cobras {} renews {}", _f.spits, _f.novas, _f.novaInside,
            _f.novaCleared, _f.novaHealed, _f.fireCount, _f.poisonNovas, _f.causticCount, _f.serpentPacks, _f.spills,
            _f.cobras, _f.renews);
        if (_hm)
            handler->PSendSysMessage("venoxis: hard mode {}", _hm->StateLine());
        handler->PSendSysMessage("venoxis: {}", StateLine());
    }

protected:
    void OnPull(Unit* /*who*/) override
    {
        _f = FightState{};
        ++_serial;
        _queue->fight = _serial;
        _queue->cloudHits.clear();
        bool const heroic = RaidBossAI::Heroic();
        _f.poisonNovaEvery = ZgVenoxis::PoisonNovaEveryMs(heroic);
        _arena.Engage(me);
        Log("leash", Acore::StringFormat("zone={} nobody_inside_ms={} boss_leash={}",
            _arena.Options().noTargetInsideZoneName, _arena.Options().evadeNoTargetInsideMs,
            _arena.Options().bossLeashArena ? "shelf+room" : "shelf"));

        if (HardMode())
        {
            _hm = CreateVenoxisHardMode(me);
            if (!_hm)
                Log("hardmode", "warning=no-factory running=heroic");
        }
        _f.enrageAt = _hm ? _hm->EnrageMs(*this) : Tune::kEnrageMs;

        Talk(TEXT_PULL);

        // VX4 / VX8 / VX10: one ZoneSet holds every cloud and pool (10% and 1 Venom a second inside).
        std::weak_ptr<HitQueue> queue = _queue;
        uint32 const serial = _serial;
        {
            MechanicRef ref = Mechanic::ZoneSet(me, BossMechanics::ZoneSets::Spec().Tick(Ms(Tune::kCloudTickMs)));
            ref.Damage(Tune::kCloudPct).TankDamage(Tune::kCloudPct).School(kSchoolNature)
                .Spell(SPELL_POISON_CLOUD_TICK).Color(BossMechanics::Color::Purple).Tag(TAG_POISON_CLOUD).NoCross()
                .OnResolve([queue, serial](BossMechanics::ResolveResult const& r)
                {
                    if (std::shared_ptr<HitQueue> q = queue.lock())
                        if (q->fight == serial)
                            q->cloudHits.insert(q->cloudHits.end(), r.hits.begin(), r.hits.end());
                });
            _f.cloudSet = ref.Handle();
        }
        // VX9 (heroic): the holy ground, a bot hazard (SPEC "Not used by bots"); its damage is the beat's.
        if (heroic)
        {
            MechanicRef ref = Mechanic::ZoneSet(me, BossMechanics::ZoneSets::Spec().Tick(Ms(Tune::kCloudTickMs)));
            ref.Color(BossMechanics::Color::Orange).Tag(TAG_CONSECRATED);
            _f.groundSet = ref.Handle();
        }

        SummonCobras();
        RefreshDescriptor();
        RenewParks();
        Log("plan", Acore::StringFormat("cobras={} spit_targets={} cloud_every={}s fire_every={}s nova_every={}s "
            "enrage={}s hm={}", CobraCount(Clamped()), SpitTargets(Clamped()), CloudEveryMs(heroic) / 1000,
            Tune::kFireEveryMs / 1000, Tune::kNovaEveryMs / 1000, _f.enrageAt / 1000, _hm ? 1 : 0));
        if (_hm)
            _hm->OnEngage(*this);
    }

    void OnFightEnd(DungeonKit::Raid::FightEnd why) override
    {
        bool const died = why == DungeonKit::Raid::FightEnd::Kill;
        if (_hm)
            _hm->OnEnd(*this, died);
        for (Fire const& fire : _f.fires)
        {
            if (fire.carried)
                Mechanic::Cancel(me, fire.carried);
            if (fire.landing)
                Mechanic::Cancel(me, fire.landing);
        }
        for (Caustic const& c : _f.caustics)
            if (c.run)
                Mechanic::Cancel(me, c.run);
        for (MechanicHandle h : { _f.cloudSet, _f.groundSet, _f.novaStack, _f.novaOut })
            if (h)
                Mechanic::Cancel(me, h);
        for (MechanicHandle h : _f.parks)
            Mechanic::Cancel(me, h);
        for (MechanicHandle h : _f.tracked)
            Mechanic::Cancel(me, h);
        for (ObjectGuid const& guid : _f.trackedSummons)
            if (Creature* summon = me->GetMap()->GetCreature(guid))
                summon->DespawnOrUnsummon();
        if (!died)
            for (uint32 spell : { uint32(SPELL_SNAKE_FORM), uint32(SPELL_RENEW), uint32(SPELL_HARD_ENRAGE) })
                me->RemoveAurasDueToSpell(spell);
        _arena.Reset();
        Log("end", Acore::StringFormat("why={} phase={} spits={} novas={} fires={} clouds={} burned={} pools={} "
            "poison_novas={} caustic={} serpent_packs={} spills={}", DungeonKit::Raid::FightEndName(why),
            PhaseName(_f.phase), _f.spits, _f.novas, _f.fireCount, _f.clouds.size(), _f.cloudsBurned, _f.pools,
            _f.poisonNovas, _f.causticCount, _f.serpentPacks, _f.spills));
        _f = FightState{};
        _hm.reset();
        ++_serial;
        _queue->fight = _serial;
        _queue->cloudHits.clear();
    }

    void OnKill(Unit* /*killer*/) override
    {
        Talk(TEXT_DEATH);
        // Stock boss_venoxis: he dies as the man, the snake taken off him.
        me->RemoveAurasDueToSpell(SPELL_SNAKE_FORM);
        AddLoot(Heroic() ? kLootListHeroic : kLootListNormal);  // rule 1: the one allowed loot add
    }

    std::string KillDetail() const override
    {
        return Acore::StringFormat("phase={} novas={} burned={} clouds={} serpent_packs={}", PhaseName(_f.phase),
            _f.novas, _f.cloudsBurned, _f.clouds.size(), _f.serpentPacks);
    }

    std::string PullDetail() const override
    {
        return Acore::StringFormat("cobras={}", CobraCount(Clamped()));
    }

    bool ZoneSummon(Creature* summon) const override
    {
        return summon && (summon->GetEntry() == NPC_COBRA || summon->GetEntry() == NPC_SERPENT);
    }

    void OnSummoned(Creature* summon) override
    {
        if (!summon)
            return;
        uint32 const entry = summon->GetEntry();
        if (entry == NPC_COBRA || entry == NPC_SERPENT)
        {
            ApplyAddHealth(summon, entry == NPC_COBRA ? Tune::kCobraHealth : Tune::kSerpentHealth);
            if (InFight())
                if (Unit* target = AddTarget(summon))
                {
                    summon->AddThreat(target, 1000.f);
                    summon->AI()->AttackStart(target);
                }
            if (_hm && InFight())
                _hm->OnSummoned(*this, summon);
            _f.parkAt = 0;      // a new add gets its pen now
        }
    }

    void DamageTaken(Unit* attacker, uint32& damage, DamageEffectType type, SpellSchoolMask mask) override
    {
        RaidBossAI::DamageTaken(attacker, damage, type, mask);
        if (_hm && InFight())
            _hm->OnDamageTaken(*this, attacker, damage);
    }

    void OnBeat() override
    {
        uint32 const now = FightMs();
        DrainQueue();
        UpdateGround(now);

        // VX6: at 30% (never under the Nova's bar: it resolves first).
        if (_f.phase == Phase::Priest && _f.novaEndsAt == kNever
            && PhaseAt(me->GetHealthPct(), _f.phase) == Phase::Snake)
            ChangeToSnake("health");

        if (!_f.enraged && now >= _f.enrageAt)
            HardEnrage();
        if (now >= _f.parkAt)
            RenewParks();
        if (_hm)
            _hm->OnBeat(*this);
    }

    void UpdateFight(uint32 diff) override
    {
        if (!_arena.Update(me, diff))
            return;
        uint32 const now = FightMs();
        DrainQueue();
        UpdateClouds(now);
        UpdateFires(now);

        if (_f.novaEndsAt != kNever && now >= _f.novaEndsAt)
            ResolveNova();

        if (now >= _f.holdUntil)
        {
            if (now >= _f.spitAt)
            {
                VenomSpit();
                _f.spitAt += Tune::kSpitEveryMs;
                if (_f.spitAt <= now)
                    _f.spitAt = now + Tune::kSpitEveryMs;
            }
            if (now >= _f.thrashAt)
            {
                DoCastSelf(kStockThrash, true);
                _f.thrashAt = now + urand(Tune::kThrashMinMs, Tune::kThrashMaxMs);
            }
            if (_f.phase == Phase::Priest)
                UpdatePriest(now);
            else
                UpdateSnake(now);
        }

        if (_hm)
            _hm->OnUpdate(*this, diff);
        DoMeleeAttackIfReady();
    }

private:
    // ---- the priest -------------------------------------------------------------------------------------------------

    void UpdatePriest(uint32 now)
    {
        bool const heroic = RaidBossAI::Heroic();
        if (now >= _f.novaAt && _f.novaEndsAt == kNever)
        {
            if (!StartNova(now, false))
                _f.novaAt = now + Tune::kRetryMs;
        }
        if (now >= _f.cloudAt)
        {
            SpitCloud("cycle");
            _f.cloudNominal += CloudEveryMs(heroic);
            if (_f.cloudNominal <= now)
                _f.cloudNominal = now + CloudEveryMs(heroic);
            _f.cloudAt = SlipOffNova(_f.cloudNominal, Tune::kCloudMarkerMs, NextNova());
        }
        if (now >= _f.fireAt)
        {
            if (!StartFire(now))
                _f.fireAt = now + Tune::kRetryMs;
            else
            {
                _f.fireNominal += Tune::kFireEveryMs;
                if (_f.fireNominal <= now)
                    _f.fireNominal = now + Tune::kFireEveryMs;
                _f.fireAt = SlipOffNova(_f.fireNominal, FireWindowMs(), NextNova());
            }
        }
        if (now >= _f.renewAt)
        {
            me->CastSpell(me, SPELL_RENEW, true);
            ++_f.renews;
            _f.renewAt = now + Tune::kRenewEveryMs;
            LogCycle("renew", Acore::StringFormat("n={}", _f.renews));
        }
    }

    // The next Nova bar a beat must keep clear of (none once the snake is out).
    std::optional<uint32> NextNova() const
    {
        if (_f.phase != Phase::Priest)
            return std::nullopt;
        return _f.novaEndsAt != kNever ? _f.novaEndsAt - Tune::kNovaCastMs : _f.novaAt;
    }

    // VX3: the bar, the emote and the bots' two shapes (venomous in, the rest out).
    bool StartNova(uint32 now, bool test)
    {
        if (me->HasUnitState(UNIT_STATE_CASTING))
            return false;
        SpellCastResult const result = me->CastSpell(me, SPELL_HOLY_NOVA_BAR, kBarCastFlags);
        if (result != SPELL_CAST_OK)
        {
            Log("holy-nova", Acore::StringFormat("refused result={} retry={}ms", uint32(result), Tune::kRetryMs));
            return false;
        }
        Talk(TEXT_HOLY_NOVA);
        _f.novaEndsAt = now + Tune::kNovaCastMs;
        if (!test)
            _f.novaAt += Tune::kNovaEveryMs;

        BossMechanics::Eligibility venomous;
        venomous.roles = BossMechanics::Role::Healer | BossMechanics::Role::Damage;
        venomous.auraSpell = SPELL_VENOM;
        venomous.minStacks = uint8(Tune::kVenomBotStackAt);
        venomous.playersOnly = true;
        MechanicRef stack = Mechanic::Stack(me, me, Tune::kNovaRadiusYd, Ms(Tune::kNovaCastMs));
        if (stack.IsValid())
        {
            stack.Eligible(venomous).Within(Shelf()).ZTolerance(Tune::kNovaZToleranceYd).Tag(TAG_HOLY_NOVA);
            _f.novaStack = stack.Handle();
        }
        // The rest keep out (the tank is never told to leave: the role mask leaves him out, SPEC "Roles").
        BossMechanics::Eligibility clean;
        clean.roles = BossMechanics::Role::Healer | BossMechanics::Role::Damage;
        clean.auraSpell = SPELL_VENOM;
        clean.minStacks = 0;
        clean.maxStacks = uint8(Tune::kVenomBotStackAt - 1);
        clean.playersOnly = true;
        MechanicRef out = Mechanic::Circle(me, me, Tune::kNovaRadiusYd, Ms(Tune::kNovaCastMs));
        if (out.IsValid())
        {
            out.Eligible(clean).Within(Shelf()).ZTolerance(Tune::kNovaZToleranceYd).Tag(TAG_HOLY_NOVA_OUT);
            _f.novaOut = out.Handle();
        }
        Log("holy-nova", Acore::StringFormat("bar n={} ends_in={}ms{}", _f.novas + 1, Tune::kNovaCastMs,
            test ? " test=1" : ""));
        return true;
    }

    void ResolveNova()
    {
        _f.novaEndsAt = kNever;
        _f.novaStack = MechanicHandle{};        // registered for the bar's length: they resolve on this tick
        _f.novaOut = MechanicHandle{};
        ++_f.novas;
        bool const heroic = RaidBossAI::Heroic();
        uint32 inside = 0;
        uint32 cleared = 0;
        for (Player* p : FightPlayers())
        {
            if (me->GetExactDist2d(p) > Tune::kNovaRadiusYd
                || std::fabs(p->GetPositionZ() - me->GetPositionZ()) > Tune::kNovaZToleranceYd)
                continue;
            ++inside;
            me->CastSpell(p, SPELL_HOLY_NOVA_HIT, true);
            cleared += ClearVenom(p, "holy-nova");
        }
        // "It also heals cobras inside."
        uint32 addsHealed = 0;
        for (ObjectGuid const& guid : summons)
        {
            Creature* add = me->GetMap()->GetCreature(guid);
            if (!add || !add->IsAlive() || (add->GetEntry() != NPC_COBRA && add->GetEntry() != NPC_SERPENT)
                || me->GetExactDist2d(add) > Tune::kNovaRadiusYd)
                continue;
            uint32 const heal = HealPoints(add->GetMaxHealth(), NovaAddHealPct(heroic));
            if (heal)
            {
                int32 const bp = int32(std::min<uint32>(heal, uint32(std::numeric_limits<int32>::max())));
                me->CastCustomSpell(add, SPELL_HOLY_NOVA_HEAL, &bp, nullptr, nullptr, true);
                ++addsHealed;
            }
        }
        uint32 const heal = HealByShare(heroic ? Tune::kHeroicNovaHealPct : Tune::kNovaHealPct, inside, "holy-nova");
        _f.novaInside += inside;
        _f.novaCleared += cleared;
        _f.novaHealed += heal;
        LogCycle("holy-nova", Acore::StringFormat("resolve n={} inside={} held={} cleared={} heal={} adds_healed={}",
            _f.novas, inside, Held(), cleared, heal, addsHealed));
    }

    // VX4: a cloud on a random fighting player's spot, nudged off the clouds already down (section 7 #23 B).
    bool SpitCloud(char const* why)
    {
        DungeonKit::PickRule rule;
        rule.nonTank = false;
        rule.maxRange = Tune::kFightRangeYd;
        Player* target = DungeonKit::PickPlayer(me, rule);
        if (!target)
            return false;
        std::vector<CloudCircle> down;
        down.reserve(_f.clouds.size());
        for (Cloud const& c : _f.clouds)
            down.push_back({ c.at.GetPositionX(), c.at.GetPositionY(), c.radius });
        Spot const from{ target->GetPositionX(), target->GetPositionY() };
        Spot const spot = NudgeCloud(from, Tune::kCloudRadiusYd, down, [this, target](float x, float y)
        {
            return OnFloor(x, y, target->GetPositionZ());
        });
        float const moved = std::hypot(spot.x - from.x, spot.y - from.y);
        if (moved > 0.01f)
            ++_f.cloudsNudged;
        Position const at = OnShelf(spot.x, spot.y, *target);
        uint32 const id = LayCloud(at, Tune::kCloudRadiusYd, false, Tune::kCloudMarkerMs, why);
        LogCycle("cloud", Acore::StringFormat("laid id={} on={} nudged={:.1f}yd overlap={:.1f} down={} why={}", id,
            target->GetName(), moved, OverlapDepth(spot.x, spot.y, Tune::kCloudRadiusYd, down), _f.clouds.size(), why));
        return id != 0;
    }

    // VX5: the mark (5 s, carried), then the lock (a point) and the landing 1.5 s later.
    bool StartFire(uint32 now)
    {
        DungeonKit::PickRule rule;
        rule.nonTank = false;
        rule.maxRange = Tune::kFightRangeYd;
        ExcludeHisTank(rule);
        Player* target = DungeonKit::PickPlayer(me, rule);
        if (!target)
            return false;
        Fire fire;
        fire.target = target->GetGUID();
        fire.lockAt = now + Tune::kFireMarkMs;
        fire.landAt = fire.lockAt + Tune::kFireLandMs;
        me->AddAura(SPELL_HOLY_FIRE_MARK, target);
        Talk(TEXT_HOLY_FIRE, target);

        // The carrier's bot takes it onto the clouds (the landing 0.5 yd inside a cloud's reach), else to the edge
        // away from the group; inside the shelf always.
        BossMechanics::DropSpotRule drop;
        drop.Room(Position(kBestDisc.x, kBestDisc.y, kShelfFloorZ), kShelfRadiusYd).Within(Shelf());
        if (_f.clouds.empty())
            drop.Edge().Away();
        for (Cloud const& c : _f.clouds)
            drop.Prefer(c.at, c.radius + Tune::kFireRadiusYd - 1.f);
        MechanicRef carried = Mechanic::Circle(me, target, Tune::kFireRadiusYd, Ms(FireWindowMs()));
        if (carried.IsValid())
        {
            carried.AnchorOn(target).DropSpot(drop).Within(Shelf()).Tag(TAG_HOLY_FIRE);
            fire.carried = carried.Handle();
        }
        _f.fires.push_back(fire);
        ++_f.fireCount;
        LogCycle("holy-fire", Acore::StringFormat("mark n={} target={} clouds={}", _f.fireCount, target->GetName(),
            _f.clouds.size()));
        return true;
    }

    void UpdateFires(uint32 now)
    {
        for (auto it = _f.fires.begin(); it != _f.fires.end();)
        {
            Fire& fire = *it;
            if (!fire.locked && now >= fire.lockAt)
            {
                fire.locked = true;
                if (fire.carried)
                    Mechanic::Cancel(me, fire.carried);
                fire.carried = MechanicHandle{};
                Player* target = ObjectAccessor::GetPlayer(*me, fire.target);
                if (!target || !target->IsInWorld() || target->GetMap() != me->GetMap())
                {
                    Log("holy-fire", "lock target=gone");
                    it = _f.fires.erase(it);
                    continue;
                }
                fire.at = target->GetPosition();
                // BM decision 7: the locked fire is a point, so it hits its carrier too.
                MechanicRef landing = Mechanic::Circle(me, BossMechanics::Anchor(fire.at), Tune::kFireRadiusYd,
                    Ms(Tune::kFireLandMs));
                if (landing.IsValid())
                {
                    landing.Damage(Tune::kFirePct).TankDamage(Tune::kFirePct).School(kSchoolHoly)
                        .Spell(SPELL_HOLY_FIRE_HIT).Within(Shelf()).Tag(TAG_HOLY_FIRE);
                    fire.landing = landing.Handle();
                }
                Log("holy-fire", Acore::StringFormat("lock target={} x={:.1f} y={:.1f}", target->GetName(),
                    fire.at.GetPositionX(), fire.at.GetPositionY()));
            }
            if (fire.locked && now >= fire.landAt)
            {
                fire.landing = MechanicHandle{};    // it resolves on this tick
                BurnCloudsTouching(fire.at, Tune::kFireRadiusYd, "holy-fire");
                it = _f.fires.erase(it);
                continue;
            }
            ++it;
        }
    }

    // ---- the snake --------------------------------------------------------------------------------------------------

    void ChangeToSnake(char const* why)
    {
        uint32 const now = FightMs();
        _f.phase = Phase::Snake;
        _f.snakeAtMs = now;
        Talk(TEXT_SNAKE);
        me->CastSpell(me, SPELL_SNAKE_FORM, true);
        me->RemoveAurasDueToSpell(SPELL_RENEW);
        // Rulings 16 and 43: no threat wipe, no cleanse. Clouds, fires, Novas and Renew stop; a marked fire lands.
        _f.novaAt = kNever;
        _f.cloudAt = kNever;
        _f.fireAt = kNever;
        _f.renewAt = kNever;
        _f.poisonNovaAt = now + _f.poisonNovaEvery;
        _f.causticAt = now + Tune::kCausticFirstMs;
        _f.serpentAt = now + Tune::kSerpentFirstMs;
        LogCycle("snake", Acore::StringFormat("why={} at={}s clouds={} poison_nova_every={}s", why, now / 1000,
            _f.clouds.size(), _f.poisonNovaEvery / 1000));
        if (_hm)
            _hm->OnSnake(*this);
    }

    void UpdateSnake(uint32 now)
    {
        if (now >= _f.poisonNovaAt)
        {
            PoisonNova();
            _f.poisonNovaAt = now + _f.poisonNovaEvery;
        }
        if (now >= _f.causticAt)
        {
            CausticFire();
            _f.causticAt = now + Tune::kCausticEveryMs;
        }
        if (now >= _f.serpentAt)
        {
            SummonSerpents(*me, SerpentCount(Clamped()), "cycle");
            _f.serpentAt = now + Tune::kSerpentEveryMs;
        }
    }

    // VX7
    void PoisonNova()
    {
        me->CastSpell(me, SPELL_POISON_NOVA, true);
        uint32 hit = 0;
        for (Player* p : FightPlayers())
        {
            me->CastSpell(p, SPELL_POISON_NOVA_HIT, true);
            AddVenom(p, int32(Tune::kPoisonNovaVenom), "poison-nova");
            ++hit;
        }
        ++_f.poisonNovas;
        LogCycle("poison-nova", Acore::StringFormat("n={} hit={} every={}s", _f.poisonNovas, hit,
            _f.poisonNovaEvery / 1000));
    }

    // VX8: no telegraph (ruling 44: the damage is the warning); the bots run it to the edge or onto a pool.
    // A carried shape with a drop spot walks its carrier's bot, and the tank's bot would walk him with it (onto the
    // clouds, or to the shelf's rim in the Serenity): the carrier picks leave out whoever holds him now. The off tank
    // and everyone else stay in (R-PRI-A m3; designer question in the F-c report).
    void ExcludeHisTank(DungeonKit::PickRule& rule) const
    {
        if (Unit* victim = me->GetVictim())
            rule.exclude.push_back(victim->GetGUID().GetRawValue());
    }

    void CausticFire()
    {
        DungeonKit::PickRule rule;
        rule.nonTank = false;
        rule.maxRange = Tune::kFightRangeYd;
        ExcludeHisTank(rule);
        std::vector<Player*> const picks = DungeonKit::PickPlayers(me, rule,
            CausticTargets(Clamped(), RaidBossAI::Heroic()));
        for (Player* p : picks)
        {
            me->CastSpell(p, SPELL_CAUSTIC_FIRE, true);
            BossMechanics::DropSpotRule drop;
            drop.Room(Position(kBestDisc.x, kBestDisc.y, kShelfFloorZ), kShelfRadiusYd).Edge().Away().Within(Shelf());
            for (Cloud const& c : _f.clouds)
                drop.Prefer(c.at, c.radius, _f.cloudSet.id);
            Caustic caustic;
            caustic.target = p->GetGUID();
            MechanicRef run = Mechanic::RunOut(me, p, Tune::kCloudRadiusYd, Ms(Tune::kCausticMs));
            if (run.IsValid())
            {
                run.NoTelegraph().DropSpot(drop).Within(Shelf()).Tag(TAG_CAUSTIC_FIRE);
                caustic.run = run.Handle();
            }
            _f.caustics.push_back(caustic);
            ++_f.causticCount;
            LogCycle("caustic-fire", Acore::StringFormat("target={} n={} pools={}", p->GetName(), _f.causticCount,
                CountPools()));
        }
    }

    void HardEnrage()
    {
        _f.enraged = true;
        me->CastSpell(me, SPELL_HARD_ENRAGE, true);
        Talk(TEXT_HARD_ENRAGE);
        LogCycle("enrage", Acore::StringFormat("at={}s", FightMs() / 1000));
    }

    // VX2: 2 per 5 players, any player fighting (the tank too, rule 13).
    void VenomSpit()
    {
        DungeonKit::PickRule rule;
        rule.nonTank = false;
        rule.maxRange = Tune::kFightRangeYd;
        std::vector<Player*> const picks = DungeonKit::PickPlayers(me, rule, SpitTargets(Clamped()));
        for (Player* p : picks)
            me->CastSpell(p, SPELL_VENOM_SPIT, true);
        ++_f.spits;
        LogCycle("venom-spit", Acore::StringFormat("n={} targets={} venom={}", _f.spits, picks.size(),
            SpitVenom(_f.phase)));
    }

    // ---- clouds and holy ground -------------------------------------------------------------------------------------

    // A cloud at `at` live after `warnMs` (the marker); its fog stalker stands when it goes live.
    uint32 LayCloud(Position const& at, float radius, bool pool, uint32 warnMs, char const* why)
    {
        if (!_f.cloudSet)
            return 0;
        uint32 const circle = Mechanic::ZoneSetAdd(me, _f.cloudSet, at, radius, Ms(warnMs));
        if (!circle)
        {
            Log("cloud", Acore::StringFormat("refused why={}", why));
            return 0;
        }
        Cloud cloud;
        cloud.id = _f.nextCloudId++;
        cloud.circle = circle;
        cloud.at = at;
        cloud.radius = radius;
        cloud.pool = pool;
        cloud.bornMs = FightMs() + warnMs;
        _f.clouds.push_back(cloud);
        ++_f.cloudsLaid;
        if (!warnMs)
            LookCloud(_f.clouds.back());
        return cloud.id;
    }

    void LookCloud(Cloud& cloud)
    {
        cloud.looked = true;
        if (Creature* stalker = me->SummonCreature(NPC_GROUND, cloud.at, TEMPSUMMON_MANUAL_DESPAWN))
        {
            stalker->CastSpell(stalker, SPELL_POISON_CLOUD_LOOK, true);
            cloud.stalker = stalker->GetGUID();
        }
    }

    void DropCloud(Cloud const& cloud)
    {
        if (_f.cloudSet && cloud.circle)
            Mechanic::ZoneSetRemove(me, _f.cloudSet, cloud.circle);
        if (Creature* stalker = me->GetMap()->GetCreature(cloud.stalker))
            stalker->DespawnOrUnsummon();
    }

    Cloud* FindCloud(uint32 id)
    {
        for (Cloud& c : _f.clouds)
            if (c.id == id)
                return &c;
        return nullptr;
    }

    uint32 CountPools() const
    {
        return uint32(std::count_if(_f.clouds.begin(), _f.clouds.end(), [](Cloud const& c) { return c.pool; }));
    }

    void UpdateClouds(uint32 now)
    {
        for (Cloud& c : _f.clouds)
            if (!c.looked && now >= c.bornMs)
                LookCloud(c);
    }

    // VX9 (heroic): 10 s of holy ground where a cloud burned.
    void Consecrate(Position const& at, float radius, uint32 now)
    {
        Ground ground;
        ground.at = at;
        ground.radius = radius;
        ground.endsMs = now + Tune::kConsecratedMs;
        if (_f.groundSet)
            ground.circle = Mechanic::ZoneSetAdd(me, _f.groundSet, at, radius, Ms(0), Ms(Tune::kConsecratedMs));
        if (Creature* stalker = me->SummonCreature(NPC_GROUND, at, TEMPSUMMON_TIMED_DESPAWN, Tune::kConsecratedMs))
        {
            float const scale = ConsecratedLookScale(radius);
            if (scale > 1.f)
                stalker->SetObjectScale(scale);
            stalker->CastSpell(stalker, radius >= Tune::kConsecratedLook8AtYd ? SPELL_CONSECRATED_LOOK_8
                : SPELL_CONSECRATED_LOOK, true);
            ground.stalker = stalker->GetGUID();
        }
        _f.grounds.push_back(ground);
    }

    // The holy ground's second: 20% Holy and 1 Venom off to everyone standing on it (one hit a second however many).
    void UpdateGround(uint32 now)
    {
        _f.grounds.erase(std::remove_if(_f.grounds.begin(), _f.grounds.end(), [now](Ground const& g)
        {
            return now >= g.endsMs;
        }), _f.grounds.end());
        if (_f.grounds.empty())
            return;
        for (Player* p : FightPlayers())
        {
            bool on = false;
            for (Ground const& g : _f.grounds)
                if (p->GetExactDist2d(g.at) <= g.radius && std::fabs(p->GetPositionZ() - g.at.GetPositionZ()) <= 5.f)
                {
                    on = true;
                    break;
                }
            if (!on)
                continue;
            me->CastSpell(p, SPELL_CONSECRATED_HIT, true);
            AddVenom(p, -int32(Tune::kConsecratedVenomOff), "consecrated");
        }
    }

    void DrainQueue()
    {
        if (_queue->cloudHits.empty())
            return;
        std::vector<ObjectGuid> hits;
        hits.swap(_queue->cloudHits);
        for (ObjectGuid const& guid : hits)
            if (Player* p = ObjectAccessor::GetPlayer(*me, guid))
                AddVenom(p, int32(Tune::kCloudVenomPerTick), "cloud");
    }

    // ---- units, parks, the floor ------------------------------------------------------------------------------------

    // Df-30: 1 per 5 at the pull, at the stock cobra spots (then four more), each on the off tank (OnSummoned).
    void SummonCobras()
    {
        uint32 const n = CobraCount(Clamped());
        for (uint32 i = 0; i < n; ++i)
        {
            ZulGurubRework::Point3 const& p = kCobraSpots[i % kCobraSpotCount];
            Position spot = OnShelf(p.x, p.y, *me);
            spot.SetOrientation(p.o);
            if (me->SummonCreature(NPC_COBRA, spot, TEMPSUMMON_CORPSE_TIMED_DESPAWN, 5000))
                ++_f.cobras;
        }
        Log("cobras", Acore::StringFormat("summoned={} of={}", _f.cobras, n));
    }

    // Rule 17: the assist tank first (a tank who is not his victim), then the nearest fighting player.
    Unit* AddTarget(Creature* add)
    {
        Unit const* mainTank = me->GetVictim();
        Player* best = nullptr;
        Player* nearest = nullptr;
        for (Player* p : FightPlayers())
        {
            if (!nearest || add->GetExactDist(p) < add->GetExactDist(nearest))
                nearest = p;
            if (p != mainTank && p->HasTankSpec() && (!best || add->GetExactDist(p) < add->GetExactDist(best)))
                best = p;
        }
        return best ? static_cast<Unit*>(best) : static_cast<Unit*>(nearest);
    }

    // Bots: the main tank holds him on the best disc; the tanks pen each add 21 yd away, out of the Nova.
    void RenewParks()
    {
        for (MechanicHandle h : _f.parks)
            Mechanic::Cancel(me, h);
        _f.parks.clear();
        uint32 constexpr kParkMs = 20000;
        uint32 constexpr kParkRenewMs = 15000;
        BossMechanics::Eligibility tankOnly;
        tankOnly.roles = BossMechanics::Role::Tank;
        if (_f.tankSpot)
        {
            MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(*_f.tankSpot), kTankSpotRadiusYd,
                Ms(kParkMs));
            ref.Park(me).NoTelegraph().Eligible(tankOnly).Within(Shelf()).Tag(TAG_TANK_SPOT);
            _f.parks.push_back(ref.Handle());
        }
        Position const pen(kCobraPen.x, kCobraPen.y, kCobraPen.z);
        for (ObjectGuid const& guid : summons)
        {
            Creature* add = me->GetMap()->GetCreature(guid);
            if (!add || !add->IsAlive() || (add->GetEntry() != NPC_COBRA && add->GetEntry() != NPC_SERPENT))
                continue;
            MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(pen), kPenRadiusYd, Ms(kParkMs));
            ref.Park(add).NoTelegraph().Eligible(tankOnly).Within(Shelf()).Tag(TAG_COBRA_PEN);
            _f.parks.push_back(ref.Handle());
        }
        _f.parkAt = FightMs() + kParkRenewMs;
    }

    // A point on the shelf's floor (the map's height near the shelf's), else `fallback`'s spot.
    bool OnFloor(float x, float y, float nearZ) const
    {
        if (std::hypot(x - kBestDisc.x, y - kBestDisc.y) > kShelfRadiusYd - 1.f)
            return false;
        float const z = me->GetMapHeight(x, y, nearZ + 4.f);
        return z > INVALID_HEIGHT && OnShelfZ(z) && std::fabs(z - nearZ) <= kShelfFloorDz;
    }

    Position OnShelf(float x, float y, Position const& fallback) const
    {
        float const nearZ = OnShelfZ(fallback.GetPositionZ()) ? fallback.GetPositionZ() : kShelfFloorZ;
        if (!OnFloor(x, y, nearZ))
            return Position(fallback.GetPositionX(), fallback.GetPositionY(), fallback.GetPositionZ());
        return Position(x, y, me->GetMapHeight(x, y, nearZ + 4.f));
    }

    FightState _f;
    std::unique_ptr<VenoxisHardMode> _hm;
    std::shared_ptr<HitQueue> _queue;
    uint32 _serial = 0;
    DungeonKit::ArenaGuard _arena;
};

// ---- the cobras and serpents (npc_zg_venoxis_add) -------------------------------------------------------------------

struct npc_zg_venoxis_add : public ScriptedAI
{
    explicit npc_zg_venoxis_add(Creature* creature) : ScriptedAI(creature) { }

    void Reset() override
    {
        _biteMs = Tune::kBiteFirstMs;
    }

    void SpellHitTarget(Unit* target, SpellInfo const* spell) override
    {
        if (!spell || spell->Id != SPELL_VENOM_BITE || !target)
            return;
        if (boss_venoxis_rework* boss = boss_venoxis_rework::InInstanceOf(me))
            boss->BiteLanded(target);
    }

    void UpdateAI(uint32 diff) override
    {
        if (!UpdateVictim())
            return;
        if (_biteMs <= diff)
        {
            DoCastVictim(SPELL_VENOM_BITE, true);
            _biteMs = Tune::kBiteEveryMs;
        }
        else
            _biteMs -= diff;
        DoMeleeAttackIfReady();
    }

private:
    uint32 _biteMs = Tune::kBiteFirstMs;
};

// ---- spell and aura scripts -----------------------------------------------------------------------------------------

// VX1: poison removal takes off 2 stacks; a death on heroic spills the stacks (VX10). The tick is the kit's
// spell_dungeon_refflat_periodic (bound beside this one).
class spell_zg_venoxis_venom : public AuraScript
{
    PrepareAuraScript(spell_zg_venoxis_venom);

    void OnDispelled(DispelInfo* info)
    {
        if (info)
            info->SetRemovedCharges(uint8(Tune::kVenomDispelStacks));
    }

    void AfterRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        if (GetTargetApplication()->GetRemoveMode() != AURA_REMOVE_BY_DEATH)
            return;
        if (boss_venoxis_rework* boss = boss_venoxis_rework::Of(GetCaster()))
            boss->VenomSpill(GetTarget(), GetStackAmount());
    }

    void Register() override
    {
        OnDispel += AuraDispelFn(spell_zg_venoxis_venom::OnDispelled);
        AfterEffectRemove += AuraEffectRemoveFn(spell_zg_venoxis_venom::AfterRemove, EFFECT_0,
            SPELL_AURA_PERIODIC_DAMAGE, AURA_EFFECT_HANDLE_REAL);
    }
};

// VX8: the pool where the carrier stands when it runs out (or when they die with it).
class spell_zg_venoxis_caustic_fire : public AuraScript
{
    PrepareAuraScript(spell_zg_venoxis_caustic_fire);

    void AfterRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        AuraRemoveMode const why = GetTargetApplication()->GetRemoveMode();
        if (why != AURA_REMOVE_BY_EXPIRE && why != AURA_REMOVE_BY_DEATH)
            return;
        if (boss_venoxis_rework* boss = boss_venoxis_rework::Of(GetCaster()))
            boss->CausticEnded(GetTarget(), why == AURA_REMOVE_BY_DEATH);
    }

    void Register() override
    {
        AfterEffectRemove += AuraEffectRemoveFn(spell_zg_venoxis_caustic_fire::AfterRemove, EFFECT_0,
            SPELL_AURA_PERIODIC_DAMAGE, AURA_EFFECT_HANDLE_REAL);
    }
};

// Renew: each tick heals 3% / 5 of his maximum health.
class spell_zg_venoxis_renew : public AuraScript
{
    PrepareAuraScript(spell_zg_venoxis_renew);

    void CalcAmount(AuraEffect const* /*aurEff*/, int32& amount, bool& canBeRecalculated)
    {
        if (Unit* owner = GetUnitOwner())
            amount = int32(std::min<uint32>(RenewTick(owner->GetMaxHealth()),
                uint32(std::numeric_limits<int32>::max())));
        canBeRecalculated = false;
    }

    void Register() override
    {
        DoEffectCalcAmount += AuraEffectCalcAmountFn(spell_zg_venoxis_renew::CalcAmount, EFFECT_0,
            SPELL_AURA_PERIODIC_HEAL);
    }
};

// VX10 (heroic): a player who dies in his fight leaves a cloud.
class zg_venoxis_playerscript : public PlayerScript
{
public:
    zg_venoxis_playerscript() : PlayerScript("zg_venoxis_playerscript", { PLAYERHOOK_ON_PLAYER_JUST_DIED }) { }

    void OnPlayerJustDied(Player* player) override
    {
        if (!player || !player->IsInWorld() || player->GetMapId() != kMapZulGurub)
            return;
        if (boss_venoxis_rework* boss = boss_venoxis_rework::InInstanceOf(player))
            boss->PlayerDied(player);
    }
};

// ---- `.dbtest zg venoxis <subcommand>` ----------------------------------------------------------------------------

namespace
{
    boss_venoxis_rework* FindAI(ChatHandler* handler)
    {
        Creature* boss = ZgTest::FindBoss(handler, kEntry);
        boss_venoxis_rework* ai = boss_venoxis_rework::Of(boss);
        if (boss && !ai)
            handler->SendErrorMessage("venoxis: not on boss_venoxis_rework");
        return ai;
    }

    bool FireMech(ChatHandler* handler, bool (boss_venoxis_rework::*fire)(), char const* what)
    {
        boss_venoxis_rework* ai = FindAI(handler);
        if (!ai)
            return false;
        if (!(ai->*fire)())
        {
            handler->SendErrorMessage("venoxis {}: refused (not fighting, the wrong phase or nobody to target)", what);
            return false;
        }
        handler->PSendSysMessage("venoxis {}: fired", what);
        return true;
    }

    bool HandleInfo(ChatHandler* handler)
    {
        return ZgTest::ShowBossInfo(handler, kEntry, kSlot);
    }

    bool HandleState(ChatHandler* handler)
    {
        boss_venoxis_rework* ai = FindAI(handler);
        if (!ai)
            return false;
        ai->PrintState(handler);
        return true;
    }

    bool HandleSpit(ChatHandler* handler) { return FireMech(handler, &boss_venoxis_rework::TestSpit, "spit"); }
    bool HandleNova(ChatHandler* handler) { return FireMech(handler, &boss_venoxis_rework::TestNova, "nova"); }
    bool HandleCloud(ChatHandler* handler) { return FireMech(handler, &boss_venoxis_rework::TestCloud, "cloud"); }
    bool HandleFire(ChatHandler* handler) { return FireMech(handler, &boss_venoxis_rework::TestFire, "fire"); }
    bool HandleSnake(ChatHandler* handler) { return FireMech(handler, &boss_venoxis_rework::TestSnake, "snake"); }
    bool HandlePoisonNova(ChatHandler* handler)
    {
        return FireMech(handler, &boss_venoxis_rework::TestPoisonNova, "poisonnova");
    }
    bool HandleCaustic(ChatHandler* handler) { return FireMech(handler, &boss_venoxis_rework::TestCaustic, "caustic"); }
    bool HandleSerpents(ChatHandler* handler)
    {
        return FireMech(handler, &boss_venoxis_rework::TestSerpents, "serpents");
    }
    bool HandleEnrage(ChatHandler* handler) { return FireMech(handler, &boss_venoxis_rework::TestEnrage, "enrage"); }

    // `venom <n>`: n stacks (negative removes) on the selected player, else the GM.
    bool HandleVenom(ChatHandler* handler, int32 stacks)
    {
        boss_venoxis_rework* ai = FindAI(handler);
        if (!ai)
            return false;
        Player* target = handler->getSelectedPlayerOrSelf();
        if (!ai->InFight() || !target)
        {
            handler->SendErrorMessage("venoxis venom: refused (not fighting, or no player)");
            return false;
        }
        uint32 const now = ai->AddVenom(target, stacks, "test");
        handler->PSendSysMessage("venoxis venom: {} now has {}", target->GetName(), now);
        return true;
    }

    ChatCommandTable const& VenoxisTestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info", HandleInfo, SEC_GAMEMASTER, Console::No },
            { "state", HandleState, SEC_GAMEMASTER, Console::No },
            { "spit", HandleSpit, SEC_GAMEMASTER, Console::No },
            { "nova", HandleNova, SEC_GAMEMASTER, Console::No },
            { "cloud", HandleCloud, SEC_GAMEMASTER, Console::No },
            { "fire", HandleFire, SEC_GAMEMASTER, Console::No },
            { "snake", HandleSnake, SEC_GAMEMASTER, Console::No },
            { "poisonnova", HandlePoisonNova, SEC_GAMEMASTER, Console::No },
            { "caustic", HandleCaustic, SEC_GAMEMASTER, Console::No },
            { "serpents", HandleSerpents, SEC_GAMEMASTER, Console::No },
            { "enrage", HandleEnrage, SEC_GAMEMASTER, Console::No },
            { "venom", HandleVenom, SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_venoxis_rework()
{
    RegisterDungeonReworkCreatureAI(boss_venoxis_rework, ZulGurubRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_zg_venoxis_add, ZulGurubRework::kInstanceScriptName);
    RegisterSpellScript(spell_zg_venoxis_venom);
    RegisterSpellScript(spell_zg_venoxis_caustic_fire);
    RegisterSpellScript(spell_zg_venoxis_renew);
    new zg_venoxis_playerscript();
    ZgTest::RegisterBoss(kKey, VenoxisTestCommands());
}
