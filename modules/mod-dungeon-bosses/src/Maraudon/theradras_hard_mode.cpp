/*
 * mod-dungeon-bosses, Maraudon D9H: the hard mode Mother of the Centaur (Princess Theradras, heroic only, human only;
 * handoff section 3.7), the package on D9's hooks (TheradrasFight.h). Build spec docs/dungeons/maraudon-rework.md "Hard
 * mode: Mother of the Centaur" (S:1734-1830); the pure half and every number is MotherOfTheCentaurLogic.h; the trigger
 * is npc_zaetar_bound_spirit.cpp (the instance arms, lights the loot bit at the pull and takes the amulet at the kill).
 *
 *   OnEngage   her health 430,000 (a wipe restores the old body); "the sons hold the chains": no cracking, Stone pinned
 *              at column 0 (40%), Dust and Sight at their third column (MotherNumbers; every other heroic value
 *              carries over, rule 136 logged); her yell.
 *   OnUpdate   the five fight Khans on the fight's clock (10 / 40 / 70 / 100 / 130 s) at the NAVMESH 5.9 arrivals,
 *              each 50,000 (her emote names him); every second Blood of the Khans (+20% damage a living Khan: her
 *              stacks the living Khans, a Khan's his living brothers), the War Standard's haste (a stack a second on
 *              her and every Khan while a banner stands, ceiling 20, gone when none stands) and the kill order (banners
 *              first, then the Khans, all above her). Free when the fifth Khan dies: Grief every 5 s (FreeNumbers),
 *              ShatterAll (every bond breaks, a Grief stack each, Unbound starts), Zaetar Freed (302106, faction 35)
 *              yells, roots her 3 s every 15 s (immunity 1980 lacks ROOT, section 10 #5 A) and heals every fight
 *              player 5% every 3 s.
 *   OnEnd      the auras off her, the kill order cleared, her body restored on a wipe (D9's SummonSet despawns the
 *              Khans, the banners and Zaetar).
 *
 * The Khans (npc_mara_mother_khan_rework, 302100-302104) run their own tricks from 3 s after they arrive; every shape
 * is hers (the registry owner, rule 31) and tracked by D9 (canceled with the fight):
 *   Gelk      Mother's Mending, a 3 s kickable bar every 12 s (the interrupt list); landed, she heals 4% (tag 1380)
 *   Kolk      Stampede every 10 s: the farthest fight player's 6 yd lane (the kit's LaneCharge, 2 s bar), 80%, Weakened
 *             (tag 1381), then the run
 *   Magra     Reaping Sweep every 8 s: a 2 s bar and a 90 degree, 10 yd cone at a random player (the tank too), 80%,
 *             Weakened (tag 1382)
 *   Maraudos  War Standard every 20 s: a 15,000 banner at his feet on the floor filter's cell (302105; tag 1383)
 *   Veng      Volley every 8 s: three 8 yd circles under random players (the tank too), 2 s, 60%, Weakened (tag 1384)
 *
 * The inside ghosts of Gelk, Kolk and Magra (npc_mara_khan_ghost_rework, 302108-302110; section 7 #14 A) give a human
 * without one an Amulet of Spirits by gossip and turn into their stock Khan (13741 / 13742 / 13740) when a human's
 * Manifest Spirit (21960) hits them, as the stock ghosts' SmartAI does; bots get neither (rule 138).
 *
 * Every firing logs "maraudon-build theradras <mechanic> hp=<pct> t=<s> ..." through D9's Log (the units' own lines:
 * "maraudon-build mother <mechanic> ..."). `.dbtest mara mother info|state|khan|free`.
 *
 * Mirrored stock code (AGENTS.md credit rule): none. The ghosts' manifest is the stock SmartAI's data (smart_scripts
 * 12239-12241 row 0: on Manifest Spirit, update_template to the Khan with the level), redone in C++ so a bot's cast is
 * refused.
 */

#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitBarLatch.h"
#include "DungeonKitFields.h"
#include "DungeonKitKillOrder.h"
#include "GossipDef.h"
#include "InstanceScript.h"
#include "MaraudonRework.h"
#include "MaraudonShared.h"
#include "MaraudonTestCommand.h"
#include "Map.h"
#include "MotherOfTheCentaurLogic.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "ScriptedCreature.h"
#include "ScriptedGossip.h"
#include "SpellInfo.h"
#include "StringFormat.h"
#include "TheradrasFight.h"
#include "TheradrasLogic.h"
#include <algorithm>
#include <array>
#include <list>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

using namespace Acore::ChatCommands;
using namespace MaraudonRework;
using namespace MotherOfTheCentaur;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;
using TheradrasRework::TheradrasFight;

class MotherOfTheCentaurPackageImpl;

namespace
{
    Milliseconds Ms(uint64 ms)
    {
        return Milliseconds(ms);
    }

    Position PositionOf(Point3 const& p)
    {
        return Position(p.x, p.y, p.z, p.o);
    }

    // The exact body health of a hard mode unit (the Dire Maul set; RFD amnennar_hard_mode.cpp precedent).
    void SetBodyHealth(Creature* creature, uint32 health)
    {
        if (!creature || !health || !creature->IsAlive())
            return;
        creature->SetCreateHealth(health);
        creature->SetStatFlatModifier(UNIT_MOD_HEALTH, BASE_VALUE, static_cast<float>(health));
        creature->UpdateMaxHealth();
        creature->SetHealth(creature->GetMaxHealth());
    }

    // A stacking aura at exactly `want` stacks (0: gone). The unit is its own caster (D9's Grief precedent).
    void SetStacks(Unit* unit, uint32 spell, uint32 want)
    {
        if (!unit || !unit->IsAlive())
            return;
        uint32 const have = DungeonKit::Stacks(unit, spell);
        if (!want)
        {
            if (have)
                unit->RemoveAurasDueToSpell(spell);
            return;
        }
        if (have != want)
            DungeonKit::AddStacks(unit, spell, int32(want) - int32(have), unit, 0);
    }

    // A point dropped on the platform's floor cell (rule 133); the point itself when the filter refuses it.
    Position OnFloor(WorldObject const* ref, Point3 const& p)
    {
        FloorFilter const filter = FloorFilterFor(SLOT_THERADRAS, kRemains.z);
        if (std::optional<Position> at = FloorAt(ref, filter, p.XY()))
        {
            at->SetOrientation(p.o);
            return *at;
        }
        return PositionOf(p);
    }

    void LogUnit(char const* mechanic, std::string const& detail)
    {
        DungeonKit::LogMechanic(kLogDungeon, kKey, mechanic, detail);
    }

    std::mutex& PackagesLock()
    {
        static std::mutex lock;
        return lock;
    }

    std::unordered_map<Map const*, MotherOfTheCentaurPackageImpl*>& Packages()
    {
        static std::unordered_map<Map const*, MotherOfTheCentaurPackageImpl*> packages;
        return packages;
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// The package
// ---------------------------------------------------------------------------------------------------------------------

class MotherOfTheCentaurPackageImpl final : public TheradrasRework::MotherOfTheCentaurPackage
{
public:
    explicit MotherOfTheCentaurPackageImpl(TheradrasFight& fight)
        : _map(fight.Boss() ? fight.Boss()->GetMap() : nullptr)
    {
        DungeonKit::KillOrderSpec spec;
        spec.rule.top = 5;
        spec.rule.floor = 1;                                // every listed unit above her (priority 0)
        spec.who = BossMechanics::Who::Dps;
        spec.score = DungeonKit::KillOrderScore::Custom;
        // Banners first (S:1777 "kill order first"), then the Khans; the nearest to her breaks a tie.
        spec.custom = [](Unit* owner, Creature* unit)
        {
            float const base = unit->GetEntry() == NPC_WAR_STANDARD ? 0.f : 100.f;
            return base + (owner ? owner->GetExactDist2d(unit) / 1000.f : 0.f);
        };
        spec.periodMs = Tune::kUpkeepMs;
        spec.logDungeon = kLogDungeon;
        spec.logPrefix = kKey;
        _order.Configure(std::move(spec));

        std::lock_guard<std::mutex> guard(PackagesLock());
        if (_map)
            Packages()[_map] = this;
    }

    ~MotherOfTheCentaurPackageImpl() override
    {
        std::lock_guard<std::mutex> guard(PackagesLock());
        auto it = Packages().find(_map);
        if (it != Packages().end() && it->second == this)
            Packages().erase(it);
    }

    // The package on `map` (nullptr between pulls). Only from a chat command (the world thread).
    static MotherOfTheCentaurPackageImpl* On(Map const* map)
    {
        std::lock_guard<std::mutex> guard(PackagesLock());
        auto it = Packages().find(map);
        return it == Packages().end() ? nullptr : it->second;
    }

    // ---- MotherOfTheCentaurPackage ---------------------------------------------------------------------------------

    void OnEngage(TheradrasFight& fight) override
    {
        Creature* boss = fight.Boss();
        if (!boss || !fight.Heroic())
        {
            // HardModePull is heroic only (MaraudonRework.h); a normal pull reaching here is the instance's bug.
            _inert = true;
            fight.Log("mother-inert", "not heroic: the plain fight runs");
            return;
        }
        _baseHealth = boss->GetCreateHealth();
        SetBodyHealth(boss, Tune::kHealth);
        fight.Numbers() = MotherNumbers(fight.Numbers());
        bool const atLeast = Theradras::NumbersAtLeast(fight.Numbers(), Theradras::NumbersFor(true));
        fight.Say(YELL_MOTHER_START);
        fight.Log("mother-engage", Acore::StringFormat("health={} base={} cracking={} columns={}/{}/{} "
            "at-least-heroic={} package-at-least-spec={} khans-at={}/{}/{}/{}/{}s players={}", boss->GetMaxHealth(),
            _baseHealth, fight.Numbers().cracking ? 1 : 0, int32(fight.Numbers().pinColumn[0]),
            int32(fight.Numbers().pinColumn[1]), int32(fight.Numbers().pinColumn[2]), atLeast ? 1 : 0,
            PackageNumbersAtLeastSpec() ? 1 : 0, Tune::kKhanAtMs[0] / 1000, Tune::kKhanAtMs[1] / 1000,
            Tune::kKhanAtMs[2] / 1000, Tune::kKhanAtMs[3] / 1000, Tune::kKhanAtMs[4] / 1000,
            fight.FightPlayers().size()));
    }

    void OnUpdate(TheradrasFight& fight, uint32 diff) override
    {
        if (_inert)
            return;
        Creature* boss = fight.Boss();
        if (!boss || !boss->IsInWorld())
            return;
        uint64 const now = fight.ClockMs();
        while (KhanDue(now, _summoned))
            SummonKhan(fight, "clock");
        if (now >= _upkeepDue)
        {
            _upkeepDue = now + Tune::kUpkeepMs;
            Upkeep(fight);
        }
        _order.Update(boss, diff);
        if (_republish)
        {
            _republish = false;
            _order.Publish(boss, true);     // D9's RefreshDescriptors rebuilt her descriptor without the book
        }
        if (_free)
            UpdateZaetar(fight, now);
    }

    void OnEnd(TheradrasFight& fight, bool won) override
    {
        Creature* boss = fight.Boss();
        if (boss && boss->IsInWorld())
        {
            boss->RemoveAurasDueToSpell(SPELL_BLOOD_OF_THE_KHANS);
            boss->RemoveAurasDueToSpell(SPELL_WAR_STANDARD_HASTE);
            boss->RemoveAurasDueToSpell(SPELL_ZAETAR_ROOT);
            _order.Clear(boss);
            if (!won && _baseHealth)
                SetBodyHealth(boss, _baseHealth);
        }
        if (!_inert)
            fight.Log("mother-end", Acore::StringFormat("won={} {}", won ? 1 : 0, Describe()));
    }

    // Gelk's Mending on the interrupt list (the kick table: Gelk (HM), Mother's Mending); the book republished next
    // tick (D9's Describe replaced her descriptor and dropped the book's entries).
    void DescribeExtra(TheradrasFight& /*fight*/, BossMechanics::Descriptor& d) override
    {
        if (_inert)
            return;
        d.interrupts.emplace_back(KhanEntry(Khan::Gelk), SPELL_MENDING_BAR, Tune::kMendingKickPriority,
            Ms(Tune::kMendingEveryMs));
        _republish = true;
    }

    std::string Describe() const override
    {
        return Acore::StringFormat("mother: khans={}/{} living={} banners={} blood={} haste={} free={} roots={} "
            "heals={} order={}", _summoned, kKhanCount, _living, _banners, _blood, _haste, _free ? 1 : 0, _roots,
            _heals, _order.Listed().size());
    }

    // ---- `.dbtest mara mother` --------------------------------------------------------------------------------------

    // The next Khan now (false: all five have come, or the package is inert).
    bool ForceKhan(TheradrasFight& fight)
    {
        if (_inert || _summoned >= kKhanCount)
            return false;
        SummonKhan(fight, "gm");
        return true;
    }

    // Free now (false: already free, or inert). Living Khans stay.
    bool ForceFree(TheradrasFight& fight)
    {
        if (_inert || _free)
            return false;
        Free(fight, "gm");
        return true;
    }

private:
    void SummonKhan(TheradrasFight& fight, char const* why)
    {
        Khan const k = kKhanOrder[_summoned];
        ++_summoned;
        Creature* boss = fight.Boss();
        Position const at = OnFloor(boss, kKhanArrivals[Index(k)]);
        Creature* khan = fight.Summon(KhanEntry(k), at, 0, true);
        if (!khan)
        {
            fight.Log("khan-refused", Acore::StringFormat("khan={} why={}", KhanName(k), why));
            return;
        }
        SetBodyHealth(khan, Tune::kFightKhanHealth);
        _khans[Index(k)] = khan->GetGUID();
        _order.Add(khan->GetGUID());
        fight.Say(EMOTE_KHAN_ARRIVES, khan);
        fight.Log("khan", Acore::StringFormat("khan={} why={} at=({:.1f}, {:.1f}, {:.1f}) health={} tag={}",
            KhanName(k), why, at.GetPositionX(), at.GetPositionY(), at.GetPositionZ(), khan->GetMaxHealth(),
            uint32(TAG_KHAN)));
    }

    std::vector<Creature*> LivingKhans(Creature* boss) const
    {
        std::vector<Creature*> out;
        for (ObjectGuid const& g : _khans)
            if (!g.IsEmpty())
                if (Creature* khan = ObjectAccessor::GetCreature(*boss, g))
                    if (khan->IsAlive() && khan->IsInWorld())
                        out.push_back(khan);
        return out;
    }

    std::vector<Creature*> StandingBanners(Creature* boss)
    {
        std::list<Creature*> found;
        boss->GetCreatureListWithEntryInGrid(found, NPC_WAR_STANDARD, Tune::kStandardScanYd);
        std::vector<Creature*> out;
        for (Creature* banner : found)
            if (banner && banner->IsAlive() && banner->IsInWorld())
            {
                out.push_back(banner);
                if (!_order.Contains(banner->GetGUID()))
                    _order.Add(banner->GetGUID());
            }
        return out;
    }

    void Upkeep(TheradrasFight& fight)
    {
        Creature* boss = fight.Boss();
        std::vector<Creature*> const khans = LivingKhans(boss);
        std::vector<Creature*> const banners = StandingBanners(boss);
        uint32 const living = uint32(khans.size());

        // Blood of the Khans.
        uint32 const blood = BloodStacks(living, false);
        SetStacks(boss, SPELL_BLOOD_OF_THE_KHANS, blood);
        for (Creature* khan : khans)
            SetStacks(khan, SPELL_BLOOD_OF_THE_KHANS, BloodStacks(living, true));
        if (blood != _blood)
        {
            fight.Log("blood", Acore::StringFormat("living={} her=+{:.0f}% khan=+{:.0f}% tag={}", living,
                float(blood) * Tune::kBloodPct, float(BloodStacks(living, true)) * Tune::kBloodPct, uint32(TAG_KHAN)));
            if (blood >= Tune::kBloodCeiling && !_bloodCeilingLogged)
            {
                _bloodCeilingLogged = true;
                fight.Log("blood-ceiling", Acore::StringFormat("stacks={} (RB-121: every Khan alive)", blood));
            }
        }
        _blood = blood;
        _living = living;

        // The War Standard's haste: her and every living Khan.
        uint32 const haste = HasteStacksAfterTick(_haste, uint32(banners.size()));
        if ((haste > 0) != (_haste > 0) || uint32(banners.size()) != _banners)
            fight.Log("standard", Acore::StringFormat("banners={} haste={} (+{:.0f}% attack speed) tag={}",
                banners.size(), haste, float(haste) * Tune::kStandardHastePct, uint32(TAG_STANDARD)));
        if (haste >= Tune::kStandardHasteCeiling && !_hasteCeilingLogged)
        {
            _hasteCeilingLogged = true;
            fight.Log("standard-ceiling", Acore::StringFormat("stacks={} (RB-121 ceiling; no more stacks)", haste));
        }
        _haste = haste;
        _banners = uint32(banners.size());
        SetStacks(boss, SPELL_WAR_STANDARD_HASTE, haste);
        for (Creature* khan : khans)
            SetStacks(khan, SPELL_WAR_STANDARD_HASTE, haste);

        if (!_free && FreeReady(_summoned, living))
            Free(fight, "fifth-khan");
    }

    void Free(TheradrasFight& fight, char const* why)
    {
        _free = true;
        uint64 const now = fight.ClockMs();
        fight.Numbers() = FreeNumbers(fight.Numbers());     // before ShatterAll: the clock starts with the breaks
        fight.ShatterAll("free");
        Creature* zaetar = fight.Summon(NPC_ZAETAR_FREED, PositionOf(kZaetarsSpiritSummon), 0, false);
        if (zaetar)
        {
            _zaetar = zaetar->GetGUID();
            if (zaetar->IsAIEnabled)
                zaetar->AI()->Talk(kYellZaetarFree);
        }
        _rootDue = now + Tune::kZaetarRootFirstMs;
        _healDue = now + Tune::kZaetarHealEveryMs;
        fight.Log("free", Acore::StringFormat("why={} zaetar={} grief={} clock={}ms ceiling={} broken={} tag={}", why,
            zaetar ? 1 : 0, fight.GriefStacks(), fight.Numbers().griefClockMs, fight.Numbers().griefCeiling,
            fight.BrokenCount(), uint32(TAG_FREE)));
    }

    void UpdateZaetar(TheradrasFight& fight, uint64 now)
    {
        Creature* boss = fight.Boss();
        Creature* zaetar = _zaetar.IsEmpty() ? nullptr : ObjectAccessor::GetCreature(*boss, _zaetar);
        if (!zaetar || !zaetar->IsAlive())
            return;
        if (now >= _rootDue)
        {
            _rootDue = NextDue(_rootDue, now, Tune::kZaetarRootEveryMs);
            // Zaetar's cast first; a friendly caster's negative aura refused by the engine falls back to her own
            // triggered cast (the same root, the same immunity check) [unverified in game: which path lands].
            SpellCastResult const result = zaetar->CastSpell(boss, SPELL_ZAETAR_ROOT, true);
            char const* path = "zaetar";
            if (!boss->HasAura(SPELL_ZAETAR_ROOT))
            {
                boss->CastSpell(boss, SPELL_ZAETAR_ROOT, true);
                path = "self";
            }
            ++_roots;
            fight.Log("zaetar-root", Acore::StringFormat("path={} result={} rooted={} tag={}", path, uint32(result),
                boss->HasAura(SPELL_ZAETAR_ROOT) ? 1 : 0, uint32(TAG_FREE)));
        }
        if (now >= _healDue)
        {
            _healDue = NextDue(_healDue, now, Tune::kZaetarHealEveryMs);
            uint32 healed = 0;
            for (Player* player : fight.FightPlayers())
            {
                zaetar->CastSpell(player, SPELL_ZAETAR_HEAL, true);
                ++healed;
            }
            ++_heals;
            fight.Log("zaetar-heal", Acore::StringFormat("players={} pct={:.0f} tag={}", healed, Tune::kZaetarHealPct,
                uint32(TAG_FREE)));
        }
    }

    Map const* _map = nullptr;
    bool _inert = false;
    uint32 _baseHealth = 0;
    uint32 _summoned = 0;
    std::array<ObjectGuid, kKhanCount> _khans{};
    uint64 _upkeepDue = 0;
    uint32 _living = 0;
    uint32 _blood = 0;
    bool _bloodCeilingLogged = false;
    uint32 _haste = 0;
    uint32 _banners = 0;
    bool _hasteCeilingLogged = false;
    DungeonKit::KillOrderBook _order;
    bool _republish = false;
    bool _free = false;
    ObjectGuid _zaetar;
    uint64 _rootDue = 0;
    uint64 _healDue = 0;
    uint32 _roots = 0;
    uint32 _heals = 0;
};

// ---------------------------------------------------------------------------------------------------------------------
// The fight Khans (302100-302104): melee, their trick, Blood and the haste from the package. Every shape is hers.
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    // The bars (rule 86, P1): Gelk's is the one kick of the fight; Kolk's and Magra's must land.
    constexpr DungeonKit::BarSpec kMendingBar{ .spell = SPELL_MENDING_BAR, .tag = TAG_BAR_MENDING, .name = "mending",
        .kickable = true };
    constexpr DungeonKit::BarSpec kStampedeBar{ .spell = SPELL_STAMPEDE_BAR, .tag = TAG_BAR_STAMPEDE,
        .name = "stampede", .kickable = false };
    constexpr DungeonKit::BarSpec kSweepBar{ .spell = SPELL_SWEEP_BAR, .tag = TAG_BAR_SWEEP, .name = "sweep",
        .kickable = false };
}

struct npc_mara_mother_khan_rework : public ScriptedAI
{
    explicit npc_mara_mother_khan_rework(Creature* creature) : ScriptedAI(creature), _room(Theradras::PlatformArena())
    {
        _known = KhanOf(creature->GetEntry(), _khan);
    }

    void Reset() override
    {
        Stop();
        _clockMs = 0;
        _trickDue = Tune::kTrickFirstMs;
    }

    void EnterEvadeMode(EvadeReason why) override
    {
        Stop();
        ScriptedAI::EnterEvadeMode(why);
    }

    void JustDied(Unit* killer) override
    {
        LogUnit("khan-death", Acore::StringFormat("khan={} killer={} t={}s tricks={} kicked={}", KhanName(_khan),
            killer ? killer->GetName() : "none", _clockMs / 1000, _tricks, _bars.Kicks()));
        _bars.Reset();
        _charge.Stop(me);
        CancelShapes();
    }

    void OnSpellCast(SpellInfo const* spell) override
    {
        ScriptedAI::OnSpellCast(spell);
        if (auto r = _bars.OnSpellCast(me, spell))
            OnBarEnded(*r);
    }

    void OnSpellFailed(SpellInfo const* spell) override
    {
        ScriptedAI::OnSpellFailed(spell);
        if (auto r = _bars.OnSpellFailed(me, spell))
            OnBarEnded(*r);
    }

    void MovementInform(uint32 type, uint32 id) override
    {
        _charge.MovementInform(type, id);
    }

    void UpdateAI(uint32 diff) override
    {
        MaraudonRework::NoAssist(me);       // rule 29: every boss add, every tick, before UpdateVictim
        TheradrasFight* fight = TheradrasRework::FindTheradrasFight(me->GetMap());
        if (!fight || !fight->HardMode() || !fight->Boss() || !_known)
        {
            // An orphan (the fight ended without D9's cleanup reaching this unit): gone.
            if (!_orphaned)
            {
                _orphaned = true;
                LogUnit("khan-orphan", Acore::StringFormat("entry={}", me->GetEntry()));
                me->DespawnOrUnsummon();
            }
            return;
        }
        if (auto r = _bars.Check(me))       // every tick, before the gate (rule 86)
            OnBarEnded(*r);
        UpdateCharge(*fight, diff);
        if (!UpdateVictim())
            return;
        _clockMs += diff;
        if (Busy())
            return;
        if (_clockMs >= _trickDue)
            Trick(*fight);
        if (!Busy())
            DoMeleeAttackIfReady();
    }

private:
    bool Busy() const
    {
        return _bars.Busy(me) || _charge.Running();
    }

    void Retry(char const* what)
    {
        _trickDue = _clockMs + Tune::kRetryMs;
        LogUnit("khan-retry", Acore::StringFormat("khan={} trick={} (again in 1 s)", KhanName(_khan), what));
    }

    void Trick(TheradrasFight& fight)
    {
        switch (_khan)
        {
            case Khan::Gelk: Mending(fight); break;
            case Khan::Kolk: Stampede(fight); break;
            case Khan::Magra: Sweep(fight); break;
            case Khan::Maraudos: Standard(fight); break;
            case Khan::Veng: Volley(fight); break;
        }
    }

    // ---- Gelk: Mother's Mending -------------------------------------------------------------------------------------
    void Mending(TheradrasFight& fight)
    {
        if (_bars.Start(me, nullptr, kMendingBar) != DungeonKit::BarStart::Started)
        {
            _trickDue = _clockMs + DungeonKit::BarLatch::RetryMs(kMendingBar);
            return;
        }
        _trickDue = _clockMs + Tune::kMendingEveryMs;
        ++_tricks;
        fight.Say(EMOTE_MENDING, me);
        fight.Log("mending", Acore::StringFormat("cast={}ms heal={:.0f}%", Tune::kMendingCastMs,
            Tune::kMendingHealPct));
    }

    // ---- Kolk: Stampede ---------------------------------------------------------------------------------------------
    DungeonKit::LaneChargeSpec StampedeSpec() const
    {
        DungeonKit::LaneChargeSpec spec;
        spec.strike.width = Tune::kStampedeWidthYd;
        spec.strike.overrun = Tune::kStampedeOverrunYd;
        spec.strike.warn = Ms(Tune::kStampedeCastMs);
        spec.strike.pct = Tune::kStampedePct;
        spec.strike.tankPct = Tune::kStampedePct;       // the tank too (mem: mechanics include the tank)
        spec.strike.school = SPELL_SCHOOL_NORMAL;
        spec.strike.spellId = SPELL_STAMPEDE_HIT;
        spec.strike.weakened = true;
        spec.strike.tag = TAG_STAMPEDE;
        spec.strike.zTolerance = Tune::kStampedeZToleranceYd;
        spec.room = &_room;
        spec.rayYd = Tune::kStampedeRayYd;
        spec.speed = Tune::kStampedeSpeed;
        return spec;
    }

    void Stampede(TheradrasFight& fight)
    {
        std::vector<Player*> players = fight.FightPlayers();
        if (players.empty())
            return Retry("stampede");
        std::sort(players.begin(), players.end(), [this](Player const* a, Player const* b)
        {
            return me->GetExactDist2d(a) > me->GetExactDist2d(b);
        });
        std::vector<Unit*> cands(players.begin(), players.end());
        DungeonKit::LaneChargeSpec const spec = StampedeSpec();
        DungeonKit::LanePlan plan;
        bool reached = false;
        Unit* aim = _charge.PickAim(me, cands, spec, plan, &reached);
        if (!aim)
            return Retry("stampede-no-lane");
        MechanicHandle const lane = _charge.Mark(fight.Boss(), me, plan, spec);
        if (!lane)
            return Retry("stampede-refused");
        fight.Track(lane);
        StandStill();
        me->SetFacingTo(plan.bearing);
        if (_bars.Start(me, me, kStampedeBar) != DungeonKit::BarStart::Started)
        {
            Mechanic::Cancel(fight.Boss(), lane);
            _charge.Stop(me);
            Resume();
            _trickDue = _clockMs + DungeonKit::BarLatch::RetryMs(kStampedeBar);
            return;
        }
        _lane = lane;
        _trickDue = _clockMs + Tune::kStampedeEveryMs;
        ++_tricks;
        fight.Log("stampede", Acore::StringFormat("aim={} dist={:.1f} lane={:.1f} reach={} clipped={} pct={:.0f} "
            "tag={}", aim->GetName(), plan.aimDist, plan.length, reached ? 1 : 0, plan.clipped ? 1 : 0,
            Tune::kStampedePct, uint32(TAG_STAMPEDE)));
    }

    void UpdateCharge(TheradrasFight& fight, uint32 diff)
    {
        if (!_charge.Running())
            return;
        DungeonKit::ChargeStep const step = _charge.Update(me, diff);
        if (step == DungeonKit::ChargeStep::TimedOut)
            fight.Log("stampede-timeout", "finished by a teleport to the lane's end");
        if (step == DungeonKit::ChargeStep::Arrived || step == DungeonKit::ChargeStep::TimedOut)
            Resume();
    }

    // ---- Magra: Reaping Sweep ---------------------------------------------------------------------------------------
    void Sweep(TheradrasFight& fight)
    {
        DungeonKit::PickRule rule = RandomPlayerRule(Tune::kSweepPickYd);
        rule.nonTank = false;                               // the tank included
        std::vector<Player*> const picks = DungeonKit::PickPlayers(me, rule, 1);
        if (picks.empty())
            return Retry("sweep");
        Player* target = picks.front();
        float const facing = me->GetAngle(target);
        if (_bars.Start(me, me, kSweepBar) != DungeonKit::BarStart::Started)
        {
            _trickDue = _clockMs + DungeonKit::BarLatch::RetryMs(kSweepBar);
            return;
        }
        me->SetFacingTo(facing);
        Position const apex(me->GetPositionX(), me->GetPositionY(), me->GetPositionZ(), facing);
        MechanicRef ref = Mechanic::Zone(fight.Boss(), BossMechanics::Shapes::Cone(BossMechanics::Anchor(apex),
            Tune::kSweepConeDeg, Tune::kSweepLengthYd), Ms(Tune::kSweepCastMs));
        if (ref.IsValid())
        {
            ref.Damage(Tune::kSweepPct).TankDamage(Tune::kSweepPct).School(SPELL_SCHOOL_NORMAL).Spell(SPELL_SWEEP_HIT)
                .Weakened().ZTolerance(Tune::kStampedeZToleranceYd).Within(fight.Bounds()).Tag(TAG_SWEEP);
            _sweep = ref.Handle();
            fight.Track(_sweep);
        }
        _trickDue = _clockMs + Tune::kSweepEveryMs;
        ++_tricks;
        fight.Log("sweep", Acore::StringFormat("target={} facing={:.2f} zone={} pct={:.0f} tag={}", target->GetName(),
            facing, ref.IsValid() ? 1 : 0, Tune::kSweepPct, uint32(TAG_SWEEP)));
    }

    // ---- Maraudos: War Standard -------------------------------------------------------------------------------------
    void Standard(TheradrasFight& fight)
    {
        Point3 const here{ me->GetPositionX(), me->GetPositionY(), me->GetPositionZ(), me->GetOrientation() };
        Position const at = OnFloor(me, here);
        Creature* banner = fight.Summon(NPC_WAR_STANDARD, at, 0, true);
        _trickDue = _clockMs + Tune::kStandardEveryMs;
        ++_tricks;
        if (banner)
            SetBodyHealth(banner, Tune::kWarStandardHealth);
        fight.Log("standard-planted", Acore::StringFormat("ok={} at=({:.1f}, {:.1f}) health={} tag={}",
            banner ? 1 : 0, at.GetPositionX(), at.GetPositionY(), banner ? banner->GetMaxHealth() : 0,
            uint32(TAG_STANDARD)));
    }

    // ---- Veng: Volley -----------------------------------------------------------------------------------------------
    void Volley(TheradrasFight& fight)
    {
        DungeonKit::PickRule rule = RandomPlayerRule();
        rule.nonTank = false;                               // the tank included
        std::vector<Player*> const picks = DungeonKit::PickPlayers(fight.Boss(), rule, Tune::kVolleyCount);
        if (picks.empty())
            return Retry("volley");
        uint32 drawn = 0;
        for (Player* p : picks)
        {
            MechanicRef ref = Mechanic::Circle(fight.Boss(), BossMechanics::Anchor(p->GetPosition()), Tune::kVolleyYd,
                Ms(Tune::kVolleyWarnMs));
            if (!ref.IsValid())
                continue;
            ref.Damage(Tune::kVolleyPct).TankDamage(Tune::kVolleyPct).School(SPELL_SCHOOL_NORMAL)
                .Spell(SPELL_VOLLEY_HIT).Weakened().ZTolerance(Tune::kStampedeZToleranceYd).Within(fight.Bounds())
                .Tag(TAG_VOLLEY);
            fight.Track(ref.Handle());
            ++drawn;
        }
        me->CastSpell(me, SPELL_VOLLEY_LOOK, true);
        _trickDue = _clockMs + Tune::kVolleyEveryMs;
        ++_tricks;
        fight.Log("volley", Acore::StringFormat("circles={} picked={} pct={:.0f} tag={}", drawn, picks.size(),
            Tune::kVolleyPct, uint32(TAG_VOLLEY)));
    }

    // ---- bars -------------------------------------------------------------------------------------------------------
    void OnBarEnded(DungeonKit::BarResult const& r)
    {
        TheradrasFight* fight = TheradrasRework::FindTheradrasFight(me->GetMap());
        Creature* boss = fight ? fight->Boss() : nullptr;
        if (r.tag == TAG_BAR_MENDING)
        {
            if (r.Landed() && boss && boss->IsAlive())
            {
                boss->CastSpell(boss, SPELL_MENDING_HEAL, true);    // she heals herself: no cross-faction cast
                fight->Log("mending-landed", Acore::StringFormat("heal={:.0f}% tag={}", Tune::kMendingHealPct,
                    uint32(TAG_MENDING)));
            }
            else if (r.CountsAsKick())
                LogUnit("mending-kicked", Acore::StringFormat("kicks={}", _bars.Kicks()));
            else if (r.retryMs)
                _trickDue = _clockMs + r.retryMs;
        }
        else if (r.tag == TAG_BAR_STAMPEDE)
        {
            MechanicHandle const lane = _lane;
            _lane = MechanicHandle();
            if (r.Landed() && _charge.Launch(me))
            {
                me->CastSpell(me, SPELL_STAMPEDE_LOOK, true);
                return;
            }
            if (lane && boss)
                Mechanic::Cancel(boss, lane);
            _charge.Stop(me);
            Resume();
            LogUnit("stampede-lost", Acore::StringFormat("landed={}", r.Landed() ? 1 : 0));
            if (r.retryMs)
                _trickDue = _clockMs + r.retryMs;
        }
        else if (r.tag == TAG_BAR_SWEEP)
        {
            MechanicHandle const zone = _sweep;
            _sweep = MechanicHandle();
            if (!r.Landed())
            {
                if (zone && boss)
                    Mechanic::Cancel(boss, zone);   // the bar did not land: neither does the cone
                LogUnit("sweep-lost", "");
                if (r.retryMs)
                    _trickDue = _clockMs + r.retryMs;
            }
        }
    }

    // The run's stand-still (boss_landslide_rework.cpp, after boss_glutton_rework.cpp).
    void StandStill()
    {
        me->AttackStop();
        me->SetReactState(REACT_PASSIVE);
        me->SetTarget();
        me->GetMotionMaster()->Clear();
        me->StopMoving();
    }

    void Resume()
    {
        if (!me->IsAlive())
            return;
        me->SetReactState(REACT_AGGRESSIVE);
        me->resetAttackTimer();
        if (Unit* victim = me->SelectVictim())
            AttackStart(victim);
    }

    void CancelShapes()
    {
        TheradrasFight* fight = TheradrasRework::FindTheradrasFight(me->GetMap());
        Creature* boss = fight ? fight->Boss() : nullptr;
        if (boss && _lane)
            Mechanic::Cancel(boss, _lane);
        if (boss && _sweep)
            Mechanic::Cancel(boss, _sweep);
        _lane = MechanicHandle();
        _sweep = MechanicHandle();
    }

    // RB-1: the bars, the run and the shapes (reset, evade).
    void Stop()
    {
        if (me->IsAlive())
            _bars.Cancel(me);
        _bars.Reset();
        _charge.Stop(me);
        CancelShapes();
        if (me->IsAlive())
            me->SetReactState(REACT_AGGRESSIVE);
    }

    Arena _room;
    Khan _khan = Khan::Gelk;
    bool _known = false;
    bool _orphaned = false;
    uint32 _clockMs = 0;
    uint32 _trickDue = Tune::kTrickFirstMs;
    uint32 _tricks = 0;
    DungeonKit::BarLatch _bars{ kLogDungeon, kKey };
    DungeonKit::LaneCharge _charge;
    MechanicHandle _lane;
    MechanicHandle _sweep;
};

// ---------------------------------------------------------------------------------------------------------------------
// The War Standard (302105): a rooted banner that never swings. The package reads the standing ones every second.
// ---------------------------------------------------------------------------------------------------------------------

struct npc_mara_war_standard_rework : public ScriptedAI
{
    explicit npc_mara_war_standard_rework(Creature* creature) : ScriptedAI(creature)
    {
        me->SetCombatMovement(false);
    }

    void Reset() override
    {
        me->SetReactState(REACT_PASSIVE);
        me->SetControlled(true, UNIT_STATE_ROOT);
    }

    void AttackStart(Unit* /*who*/) override { }
    void MoveInLineOfSight(Unit* /*who*/) override { }

    void JustDied(Unit* killer) override
    {
        LogUnit("standard-down", Acore::StringFormat("killer={}", killer ? killer->GetName() : "none"));
    }

    void UpdateAI(uint32 /*diff*/) override
    {
        MaraudonRework::NoAssist(me);       // rule 29: every boss add, every tick (it never swings)
        if (!TheradrasRework::FindTheradrasFight(me->GetMap()) && !_orphaned)
        {
            _orphaned = true;
            me->DespawnOrUnsummon();
        }
    }

private:
    bool _orphaned = false;
};

// ---------------------------------------------------------------------------------------------------------------------
// Zaetar Freed (302106, faction 35): the package drives his root and heal; he never fights and nothing fights him.
// ---------------------------------------------------------------------------------------------------------------------

struct npc_mara_zaetar_freed_rework : public ScriptedAI
{
    explicit npc_mara_zaetar_freed_rework(Creature* creature) : ScriptedAI(creature)
    {
        me->SetCombatMovement(false);
    }

    void Reset() override
    {
        me->SetReactState(REACT_PASSIVE);
    }

    void AttackStart(Unit* /*who*/) override { }
    void MoveInLineOfSight(Unit* /*who*/) override { }
    void UpdateAI(uint32 /*diff*/) override { }
};

// ---------------------------------------------------------------------------------------------------------------------
// The inside ghosts of Gelk, Kolk and Magra (302108-302110; section 7 #14 A)
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    uint32 constexpr kActionAmulet = 1;
    char constexpr kAmuletLine[] = "Ask the spirit for an Amulet of Spirits.";
}

struct npc_mara_khan_ghost_rework : public ScriptedAI
{
    explicit npc_mara_khan_ghost_rework(Creature* creature) : ScriptedAI(creature),
        _ghostEntry(creature->GetEntry()) { }

    // Also the respawn's (CreatureAI::JustRespawned calls Reset): Creature::Respawn puts the ghost entry back
    // (UpdateEntry(m_originalEntry)) but keeps this AI object, so a Khan killed earlier comes back a ghost again
    // (R-1-B m1). An evading Khan keeps its Khan entry and stays manifested.
    void Reset() override
    {
        if (me->GetEntry() == _ghostEntry)
            _manifested = false;
        if (!_manifested)
            me->SetReactState(REACT_PASSIVE);
    }

    void sGossipHello(Player* player) override
    {
        // Rule 138: a bot never takes an Amulet of Spirits; a player carrying one gets the engine's menu only.
        if (!player || _manifested || IsBotPlayer(player)
            || player->HasItemCount(ITEM_AMULET_OF_SPIRITS, 1, true))
            return;
        player->PlayerTalkClass->ClearMenus();
        AddGossipItemFor(player, GOSSIP_ICON_CHAT, kAmuletLine, GOSSIP_SENDER_MAIN, kActionAmulet);
        SendGossipMenuFor(player, kGhostText, me->GetGUID());
    }

    void sGossipSelect(Player* player, uint32 /*menuId*/, uint32 gossipListId) override
    {
        if (!player || player->PlayerTalkClass->GetGossipOptionAction(gossipListId) != kActionAmulet)
            return;
        CloseGossipMenuFor(player);
        if (IsBotPlayer(player))
        {
            LogUnit("ghost-amulet-refused", Acore::StringFormat("{} bot=1", player->GetName()));
            return;
        }
        if (player->HasItemCount(ITEM_AMULET_OF_SPIRITS, 1, true))
            return;     // one at a time (the gossip line hides for a carrier; a double click lands here)
        bool const given = player->AddItem(ITEM_AMULET_OF_SPIRITS, 1);
        LogUnit("ghost-amulet", Acore::StringFormat("ghost={} player={} given={}", _ghostEntry, player->GetName(),
            given ? 1 : 0));
    }

    // The stock ghosts' SmartAI (12239-12241 row 0): Manifest Spirit turns the ghost into its Khan, the level with it.
    void SpellHit(Unit* caster, SpellInfo const* spell) override
    {
        if (_manifested || !spell || spell->Id != SPELL_STOCK_MANIFEST_SPIRIT)
            return;
        Player* player = caster ? caster->ToPlayer() : nullptr;
        if (!player || IsBotPlayer(player))
        {
            LogUnit("ghost-manifest-refused", Acore::StringFormat("ghost={} by={} bot={}", _ghostEntry,
                caster ? caster->GetName() : "none", player ? 1 : 0));
            return;
        }
        uint32 const khan = GhostKhanEntry(_ghostEntry);
        if (!khan || !me->UpdateEntry(khan, me->GetCreatureData(), true))
        {
            LogUnit("ghost-manifest-failed", Acore::StringFormat("ghost={} khan={}", _ghostEntry, khan));
            return;
        }
        _manifested = true;
        me->SetFullHealth();                // UpdateEntry keeps the ghost's health (Creature::UpdateEntry)
        me->SetReactState(REACT_AGGRESSIVE);
        AttackStart(player);
        LogUnit("ghost-manifest", Acore::StringFormat("ghost={} khan={} by={} level={} health={}", _ghostEntry,
            me->GetEntry(), player->GetName(), me->GetLevel(), me->GetMaxHealth()));
    }

    void JustDied(Unit* killer) override
    {
        if (_manifested)
            LogUnit("ghost-khan-death", Acore::StringFormat("khan={} killer={}", me->GetEntry(),
                killer ? killer->GetName() : "none"));
    }

    void UpdateAI(uint32 /*diff*/) override
    {
        if (!_manifested)
            return;
        MaraudonRework::NoAssist(me);       // rule 29: a hostile Khan, every tick, before UpdateVictim
        if (!UpdateVictim())
            return;
        DoMeleeAttackIfReady();
    }

private:
    uint32 _ghostEntry = 0;
    bool _manifested = false;
};

// ---------------------------------------------------------------------------------------------------------------------
// `.dbtest mara mother <subcommand>`
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    bool HandleInfo(ChatHandler* handler)
    {
        return MaraudonTest::ShowBossInfo(handler, NPC_THERADRAS, SLOT_THERADRAS);
    }

    bool HandleState(ChatHandler* handler)
    {
        InstanceScript* instance = MaraudonTest::GmInstance(handler);
        if (!instance)
            return false;
        MaraudonTest::PrintRunState(handler, instance);
        Map* map = handler->GetPlayer()->GetMap();
        TheradrasFight* fight = TheradrasRework::FindTheradrasFight(map);
        handler->PSendSysMessage("package registered {}; fight live {}; hard mode pull {}",
            TheradrasRework::MotherOfTheCentaurRegistered() ? 1 : 0, fight ? 1 : 0, fight && fight->HardMode() ? 1 : 0);
        MotherOfTheCentaurPackageImpl* package = fight && fight->HardMode() ? MotherOfTheCentaurPackageImpl::On(map)
            : nullptr;
        if (package)
            handler->PSendSysMessage("{} | clock {}s grief {} broken {}", package->Describe(), fight->ClockMs() / 1000,
                fight->GriefStacks(), fight->BrokenCount());
        return true;
    }

    MotherOfTheCentaurPackageImpl* Running(ChatHandler* handler, TheradrasFight** fightOut)
    {
        if (!MaraudonTest::RequireMara(handler))
            return nullptr;
        Map* map = handler->GetPlayer()->GetMap();
        TheradrasFight* fight = TheradrasRework::FindTheradrasFight(map);
        MotherOfTheCentaurPackageImpl* package = fight && fight->HardMode() ? MotherOfTheCentaurPackageImpl::On(map)
            : nullptr;
        if (!package)
        {
            handler->SendErrorMessage("{}", "No Mother of the Centaur pull is running (`.dbtest mara hardmode on` on "
                "heroic, then pull Theradras).");
            return nullptr;
        }
        *fightOut = fight;
        return package;
    }

    // `khan`: the next fight Khan now.
    bool HandleKhan(ChatHandler* handler)
    {
        TheradrasFight* fight = nullptr;
        MotherOfTheCentaurPackageImpl* package = Running(handler, &fight);
        if (!package)
            return false;
        bool const ok = package->ForceKhan(*fight);
        handler->PSendSysMessage("Mother of the Centaur: {}.", ok ? "the next Khan is called"
            : "refused (all five have come)");
        return ok;
    }

    // `free`: Free now (the bonds shatter, Zaetar comes; living Khans stay).
    bool HandleFree(ChatHandler* handler)
    {
        TheradrasFight* fight = nullptr;
        MotherOfTheCentaurPackageImpl* package = Running(handler, &fight);
        if (!package)
            return false;
        bool const ok = package->ForceFree(*fight);
        handler->PSendSysMessage("Mother of the Centaur: {}.", ok ? "Free" : "refused (already free)");
        return ok;
    }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info",  HandleInfo,  SEC_GAMEMASTER, Console::No },
            { "state", HandleState, SEC_GAMEMASTER, Console::No },
            { "khan",  HandleKhan,  SEC_GAMEMASTER, Console::No },
            { "free",  HandleFree,  SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_theradras_hard_mode_rework()
{
    TheradrasRework::RegisterMotherOfTheCentaur([](TheradrasFight& fight)
    {
        return std::make_unique<MotherOfTheCentaurPackageImpl>(fight);
    });
    RegisterDungeonReworkCreatureAI(npc_mara_mother_khan_rework, MaraudonRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_mara_war_standard_rework, MaraudonRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_mara_zaetar_freed_rework, MaraudonRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_mara_khan_ghost_rework, MaraudonRework::kInstanceScriptName);
    MaraudonTest::RegisterBoss(MotherOfTheCentaur::kKey, TestCommands());
}
