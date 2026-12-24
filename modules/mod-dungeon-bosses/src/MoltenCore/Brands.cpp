/*
 * mod-dungeon-bosses, Molten Core: Brands.h's engine half (WP KT-MC; HANDOFF 3.12). Mirrored stock code (AGENTS.md
 * credit rule): none.
 */

#include "Brands.h"
#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitFields.h"
#include "InstanceScript.h"
#include "Map.h"
#include "MoltenCoreTestCommand.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "ScriptMgr.h"
#include "ScriptedCreature.h"
#include "SpellAuras.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include <algorithm>
#include <map>
#include <mutex>

namespace MoltenCoreKit
{
    namespace
    {
        constexpr uint8 kSchoolFire = 2;
        constexpr uint8 kSchoolArcane = 6;
        constexpr int8 kFireswornPriority = 20;         // above every add of the ten fights
        constexpr uint32 kRowCheckMs = 1000;
        constexpr uint32 kPortalLookMs = 1000;          // past the burst

        // Auras that say "already carrying a brand".
        constexpr std::array<uint32, 5> kBrandMarks{ SPELL_BRAND_KINDLING_MARK, SPELL_BRAND_FIRESWORN_MARK,
            SPELL_BRAND_BOMB, SPELL_BRAND_GATE_MARK, SPELL_BRAND_CHAIN_BOND };

        Milliseconds Ms(uint32 ms)
        {
            return Milliseconds(ms);
        }

        void Say(char const* mechanic, std::string const& detail)
        {
            DungeonKit::LogMechanic(kLogDungeon, "brands", mechanic, detail);
        }

        // One firing director an instance.
        struct Lease
        {
            BrandDirector* director = nullptr;
            ObjectGuid owner;
            bool boss = false;
        };

        struct LeaseBook
        {
            std::mutex lock;
            std::map<uint64, Lease> byMap;
        };

        LeaseBook& Leases()
        {
            static LeaseBook book;
            return book;
        }
    }

    BrandDirector::BrandDirector() = default;

    BrandDirector::~BrandDirector()
    {
        DropLease();
    }

    BrandDirector* BrandDirector::OnMap(Map const* map, ObjectGuid* owner)
    {
        LeaseBook& book = Leases();
        std::lock_guard<std::mutex> guard(book.lock);
        auto const it = book.byMap.find(DungeonKit::RaidTest::KeyOf(map));
        if (it == book.byMap.end())
            return nullptr;
        if (owner)
            *owner = it->second.owner;
        return it->second.director;
    }

    bool BrandDirector::TakeLease(Creature* owner)
    {
        bool const boss = _fight.slot < kBossCount;
        LeaseBook& book = Leases();
        std::lock_guard<std::mutex> guard(book.lock);
        Lease& lease = book.byMap[_mapKey];
        if (lease.director && lease.director != this)
        {
            if (!boss || lease.boss)
                return false;
            lease.director->_leased = false;    // a boss takes the place of a trash pack
            lease.director->_schedule.Stop();
        }
        lease = { this, owner->GetGUID(), boss };
        _leased = true;
        return true;
    }

    void BrandDirector::DropLease()
    {
        if (!_mapKey)
            return;
        LeaseBook& book = Leases();
        std::lock_guard<std::mutex> guard(book.lock);
        auto const it = book.byMap.find(_mapKey);
        if (it != book.byMap.end() && it->second.director == this)
            book.byMap.erase(it);
        _leased = false;
    }

    // ---- the frame -------------------------------------------------------------------------------------------------

    void BrandDirector::FightBegan(Creature* owner, BrandFight fight)
    {
        if (!owner || !owner->IsInWorld())
            return;
        if (_fighting)
            FightEnded(owner);
        _fight = std::move(fight);
        _owner = owner->GetGUID();
        _mapKey = DungeonKit::RaidTest::KeyOf(owner->GetMap());
        _turn.reset();
        _turned = 0;
        _fired = 0;
        _rowMs = kRowCheckMs;
        _fighting = true;

        PoolSpec pool;
        pool.radius = BrandTune::kKressRadius;
        pool.pct = BrandTune::kKressPct;
        pool.lifeMs = BrandTune::kKressLifeMs;
        pool.burnSpell = SPELL_BRAND_KINDLING_BURN;
        pool.tag = TAG_BRAND_KRESS_POOL;
        pool.color = BossMechanics::Color::Green;
        pool.onDrop = [this](uint32 /*id*/, Position const& at)
        {
            if (_turn && _turn->poolTurns && _turn->poolTurns(at))
                Turned(BRAND_KRESS);
        };
        _pools.Configure(std::move(pool));

        CurseSpec curse;
        curse.spell = SPELL_BRAND_CURSE;
        curse.cap = BrandTune::kMohnCap;
        curse.perFireHit = BrandTune::kMohnPerFire;
        _curse.Configure(std::move(curse));

        StandardSpec spear;
        spear.spearSpell = SPELL_BRAND_SPEAR_HIT;
        spear.spearTag = TAG_BRAND_KORO_SPEAR;
        spear.lifeMs = BrandTune::kKoroLifeMs;
        spear.burnSpell = SPELL_BRAND_STANDARD_BURN;
        spear.burnTag = TAG_BRAND_KORO_BURN;
        spear.inspireSpell = SPELL_BRAND_INSPIRE;
        spear.pullSpell = SPELL_BRAND_SPEAR_PULL;
        spear.pullHitSpell = SPELL_BRAND_SPEAR_PULL_HIT;
        spear.pullTag = TAG_BRAND_KORO_PULL;
        spear.piercedSpell = SPELL_BRAND_PIERCED;
        spear.piercedMax = 1;
        spear.enemies = [this]() { return _fight.enemies ? _fight.enemies() : std::vector<Creature*>(); };
        spear.onPierce = [this](ObjectGuid /*puller*/, Creature* target)
        {
            if (_turn && target && target->GetGUID() == _owner)
                Turned(BRAND_KORO);
        };
        _standards.Configure(std::move(spear));

        InstanceScript* const instance = McInstance(owner);
        uint32 const held = BrandsInFight(instance, _fight.slot);
        uint32 const last = instance ? instance->GetData(DATA_BRAND_LAST) : 0;
        if (held && TakeLease(owner))
            _schedule.Start({}, instance->GetData(DATA_BRAND_ORDER), held, last ? last - 1 : uint32(BRAND_NONE));
        else
            _schedule.Stop();
        if (held)
            Say("fight", Acore::StringFormat("slot={} brands={:#04x} last={} leased={} count={}", _fight.slot, held,
                last ? BrandName(last - 1) : "none", _leased ? 1 : 0, _fight.held));
    }

    void BrandDirector::FightEnded(Creature* owner)
    {
        if (!_fighting)
            return;
        if (_schedule.Held() || _fired)
            Say("end", Acore::StringFormat("slot={} {}", _fight.slot, StateLine()));
        _fighting = false;
        _schedule.Stop();
        ClearShapes(owner);
        _turn.reset();
        DropLease();
    }

    void BrandDirector::ClearShapes(Creature* owner)
    {
        if (!owner)
            return;
        _pools.Clear(owner);
        if (_cursed)            // never the stacks another fight of this instance put on
            _curse.Clear(owner);
        _cursed = false;
        for (auto const& march : _marches)
            march->Stop(owner, true);
        _marches.clear();
        for (Gate const& gate : _gates)
            for (ObjectGuid const& guid : gate.players)
                if (Player* p = ObjectAccessor::GetPlayer(*owner, guid))
                    p->RemoveAurasDueToSpell(SPELL_BRAND_GATE_MARK);
        _gates.clear();
        for (ObjectGuid const& guid : _portals)
            if (Creature* portal = ObjectAccessor::GetCreature(*owner, guid))
                portal->DespawnOrUnsummon();
        _portals.clear();
        _bombs.Clear(owner);
        _standards.Clear(owner);
        for (auto const& chain : _chains)
            EndChain(owner, *chain);
        _chains.clear();
        _curseCheckMs = 0;
    }

    // The kill order row of the marching Firesworn: put back whenever a boss's Describe replaced the descriptor.
    void BrandDirector::KeepRows(Creature* owner)
    {
        if (!(_schedule.Held() & BrandBit(BRAND_BLAZ)) && _marches.empty())
            return;
        BossMechanics::Registry const* reg = BossMechanics::Registry::Get(owner->GetMap());
        BossMechanics::Encounter const* enc = reg ? reg->FindEncounter(owner->GetGUID()) : nullptr;
        if (!enc)
            return;
        auto const mine = [](BossMechanics::TargetEntry const& t) { return t.entry == NPC_BRAND_FIRESWORN; };
        if (std::any_of(enc->descriptor.targets.begin(), enc->descriptor.targets.end(), mine))
            return;
        Mechanic::EditDescriptor(owner, [](BossMechanics::Descriptor& d)
        {
            d.targets.emplace_back(NPC_BRAND_FIRESWORN, kFireswornPriority);
        });
    }

    void BrandDirector::Update(Creature* owner, uint32 diff)
    {
        if (!_fighting || !owner)
            return;
        _pools.Update(owner, diff);
        _curse.Update(owner, diff);
        _bombs.Update(owner, diff);
        _standards.Update(owner, diff);
        for (auto const& march : _marches)
            march->Update(owner, diff);
        std::erase_if(_marches, [](std::unique_ptr<FireswornMarch> const& m) { return !m->Active(); });

        std::vector<Gate> open;
        std::erase_if(_gates, [diff, &open](Gate& g)
        {
            g.leftMs = g.leftMs > diff ? g.leftMs - diff : 0;
            if (g.leftMs)
                return false;
            open.push_back(g);
            return true;
        });
        for (Gate const& gate : open)
            OpenGate(owner, gate.players);

        for (auto const& chain : _chains)
        {
            chain->chain.Update(owner, diff);
            if (!chain->chain.Active())
                EndChain(owner, *chain);
            else if (_turn && chain->chain.AcrossMs(owner, owner->GetPosition(), _turn->chainYd)
                >= TurnTune::kChainMs)
                Turned(BRAND_THERI);
        }
        std::erase_if(_chains, [](std::unique_ptr<Chain> const& c) { return !c->chain.Active(); });

        if (_curseCheckMs)
        {
            _curseCheckMs = _curseCheckMs > diff ? _curseCheckMs - diff : 0;
            if (!_curseCheckMs && _turn && !_curse.Carriers(owner))
                Turned(BRAND_MOHN);
        }

        _rowMs += diff;
        if (_rowMs >= kRowCheckMs)
        {
            _rowMs = 0;
            KeepRows(owner);
            // The other fight of the instance is over: this one's beats begin now.
            if (!_leased && !_turn)
            {
                InstanceScript* const instance = McInstance(owner);
                uint32 const held = BrandsInFight(instance, _fight.slot);
                if (held && TakeLease(owner))
                {
                    uint32 const last = instance->GetData(DATA_BRAND_LAST);
                    _schedule.Start({}, instance->GetData(DATA_BRAND_ORDER), held,
                        last ? last - 1 : uint32(BRAND_NONE));
                }
            }
        }

        std::vector<BrandSchedule::Fired> const now = _schedule.Update(diff,
            [this](uint32 brand) { return _fight.busy && _fight.busy(brand); },
            [this](uint32 brand) { return _turn && _turn->holds && _turn->holds(brand); });
        for (BrandSchedule::Fired const& f : now)
        {
            bool const fired = Fire(owner, f.brand);
            if (!_turn)
                NoteBrand(McInstance(owner), f.brand);      // its turn is spent, fired or not
            Say("beat", Acore::StringFormat("brand={} due={:.1f} at={:.1f} fired={}", BrandName(f.brand),
                f.dueMs / 1000.f, f.atMs / 1000.f, fired ? 1 : 0));
        }
    }

    // ---- the hard mode phase ---------------------------------------------------------------------------------------

    void BrandDirector::StopCarried(Creature* owner)
    {
        _schedule.Stop();
        ClearShapes(owner);
    }

    void BrandDirector::BeginTurning(Creature* owner, TurnSpec spec)
    {
        if (!_fighting || !owner)
            return;
        StopCarried(owner);
        _turn = std::move(spec);
        _turned = 0;
        TakeLease(owner);
        BrandScheduleSpec beats;
        beats.firstMs = kTurnFirstMs;
        beats.periodMs = kTurnPeriodMs;
        _schedule.Start(beats, TurnOrderPacked(), kBrandMaskAll, BRAND_NONE);
        Say("turning", Acore::StringFormat("near={:.0f}", _turn->nearYd));
    }

    void BrandDirector::Turned(uint32 brand)
    {
        if (!_turn || (_turned & BrandBit(brand)))
            return;
        _turned |= BrandBit(brand);
        _schedule.Retire(brand);
        Say("turned", Acore::StringFormat("brand={} count={}", BrandName(brand), BrandCount(_turned)));
        if (_turn->onTurned)
            _turn->onTurned(brand);
    }

    bool BrandDirector::NearOwner(Creature const* owner, Position const& at) const
    {
        return _turn && owner && at.GetExactDist2d(owner) <= _turn->nearYd;
    }

    // ---- the picks -------------------------------------------------------------------------------------------------

    std::vector<Player*> BrandDirector::Pick(Creature* owner, uint32 count) const
    {
        GuidSet tanks;
        if (_fight.enemies)
            for (Creature* c : _fight.enemies())
                if (Unit* victim = c->GetVictim())
                    tanks.insert(victim->GetGUID());
        std::vector<uint32> const marks = _fight.markAuras ? _fight.markAuras() : std::vector<uint32>();
        std::vector<BrandCandidate> pool;
        for (Player* p : LivingPlayers(owner, _fight.rangeYd))
        {
            if (_fight.outOfPlay && _fight.outOfPlay(p))
                continue;
            auto const carries = [p](uint32 aura) { return p->HasAura(aura); };
            bool const marked = std::any_of(kBrandMarks.begin(), kBrandMarks.end(), carries)
                || std::any_of(marks.begin(), marks.end(), carries);
            pool.push_back({ p->GetGUID().GetRawValue(), tanks.count(p->GetGUID()) != 0, marked });
        }
        std::vector<Player*> out;
        for (uint64 const raw : PickBranded(std::move(pool), count, [](uint32 n) { return urand(0, n - 1); }))
            if (Player* p = ObjectAccessor::GetPlayer(*owner, ObjectGuid(raw)))
                out.push_back(p);
        return out;
    }

    // ---- the seven -------------------------------------------------------------------------------------------------

    bool BrandDirector::Fire(Creature* owner, uint32 brand)
    {
        if (!owner || !_fighting)
            return false;
        GuidVector picked;
        bool fired = false;
        switch (brand)
        {
            case BRAND_KRESS:
                fired = FireKress(owner, picked);
                break;
            case BRAND_MOHN:
                fired = FireMohn(owner);
                break;
            case BRAND_BLAZ:
                fired = FireBlaz(owner, picked);
                break;
            case BRAND_MAZJ:
                fired = FireMazj(owner, picked);
                break;
            case BRAND_ZETH:
                fired = FireZeth(owner, picked);
                break;
            case BRAND_KORO:
                fired = FireKoro(owner, picked);
                break;
            case BRAND_THERI:
                fired = FireTheri(owner, picked);
                break;
            default:
                return false;
        }
        if (!fired)
            return false;
        ++_fired;
        RaidEmote(owner, Acore::StringFormat("The brand of {} flares.", BrandName(brand)));
        if (_turn && _turn->onFired)
            _turn->onFired(brand, picked);
        return true;
    }

    bool BrandDirector::FireKress(Creature* owner, GuidVector& picked)
    {
        for (Player* p : Pick(owner, DungeonKit::RaidCount::Targets(_fight.held, BrandTune::kKressPer)))
            if (_pools.Mark(owner, p, BrandTune::kKressMarkMs, SPELL_BRAND_KINDLING_MARK, TAG_BRAND_KRESS_MARK))
                picked.push_back(p->GetGUID());
        return !picked.empty();
    }

    bool BrandDirector::FireMohn(Creature* owner)
    {
        _cursed = true;
        _curse.AddAll(owner, BrandTune::kMohnStacks);
        if (_turn)
            _curseCheckMs = TurnTune::kCleanMs;
        return true;
    }

    bool BrandDirector::FireBlaz(Creature* owner, GuidVector& picked)
    {
        std::vector<Player*> const goal = Pick(owner, 1);
        if (goal.empty())
            return false;
        Player* const player = goal.front();
        DungeonKit::FloorSpotRules rules;
        rules.near = DungeonKit::PlaneOf(player);
        rules.minRange = BrandTune::kBlazRiseYd - 2.f;
        rules.maxRange = BrandTune::kBlazRiseYd + 2.f;
        DungeonKit::FloorProbe probe;
        probe.z = player->GetPositionZ();
        probe.zBand = 8.f;
        probe.probeUp = 8.f;
        probe.reachable = true;
        std::optional<Position> const at = DungeonKit::PickFloorSpot(player, nullptr, rules, probe);
        // No reachable floor at that distance: he rises where the owner stands on dry floor, never in the lava.
        Position const spot = DrySpot(owner, at ? *at : owner->GetPosition());
        Creature* unit = owner->SummonCreature(NPC_BRAND_FIRESWORN, spot, TEMPSUMMON_MANUAL_DESPAWN);
        if (!unit)
            return false;
        uint32 const full = DungeonKit::RaidCount::HealthFor(_fight.held, BrandTune::kBlazHealthPerPlayer);
        DungeonKit::RaidCount::ApplyHealth(unit, DungeonKit::Raid::ScaledPerPlayer(full, _fight.healthPct));
        unit->CastSpell(unit, SPELL_FIRESWORN_RISE, true);

        MarchSpec spec;
        spec.radius = 15.f;
        spec.touchPct = BrandTune::kBlazTouchPct;
        spec.killPct = BrandTune::kBlazKillPct;
        spec.burstSpell = SPELL_BRAND_FIRESWORN_BURST;
        spec.markAura = SPELL_BRAND_FIRESWORN_MARK;
        spec.fleeTag = TAG_BRAND_BLAZ_FLEE;
        spec.flee = !_turn;             // hard mode phase: D10H leads the bot, so that it bursts near him
        spec.burstTag = TAG_BRAND_BLAZ_BURST;
        spec.pickNext = [this](Creature* c) -> Unit*
        {
            Creature* boss = ObjectAccessor::GetCreature(*c, _owner);
            std::vector<Player*> const next = boss ? Pick(boss, 1) : std::vector<Player*>();
            return next.empty() ? nullptr : next.front();
        };
        spec.onBurst = [this](Creature* c, Position const& where, bool killed)
        {
            Say("firesworn-burst", Acore::StringFormat("killed={}", killed ? 1 : 0));
            if (Creature* boss = ObjectAccessor::GetCreature(*c, _owner); NearOwner(boss, where))
                Turned(BRAND_BLAZ);
        };
        auto march = std::make_unique<FireswornMarch>();
        if (!march->Start(owner, unit, player, std::move(spec)))
        {
            unit->DespawnOrUnsummon();
            return false;
        }
        _marches.push_back(std::move(march));
        KeepRows(owner);
        picked.push_back(player->GetGUID());
        return true;
    }

    bool BrandDirector::FireMazj(Creature* owner, GuidVector& picked)
    {
        for (Player* p : Pick(owner, 2))
            picked.push_back(p->GetGUID());
        if (picked.empty())
            return false;
        if (!_turn)
        {
            OpenGate(owner, picked);
            return true;
        }
        for (ObjectGuid const& guid : picked)
            if (Player* p = ObjectAccessor::GetPlayer(*owner, guid))
                if (Aura* aura = owner->AddAura(SPELL_BRAND_GATE_MARK, p))
                    aura->SetDuration(int32(BrandTune::kMazjMarkMs));
        _gates.push_back({ picked, BrandTune::kMazjMarkMs });
        return true;
    }

    void BrandDirector::OpenGate(Creature* owner, GuidVector const& players)
    {
        std::erase_if(_portals, [owner](ObjectGuid const& g) { return !ObjectAccessor::GetCreature(*owner, g); });
        uint32 display = kDisplayPortalBlue;
        bool turned = false;
        for (ObjectGuid const& guid : players)
        {
            Player* p = ObjectAccessor::GetPlayer(*owner, guid);
            if (!CountsAsPlayer(p))
                continue;
            Position const at = p->GetPosition();
            Mechanic::Circle(owner, at, BrandTune::kMazjRadius, Ms(BrandTune::kMazjWarnMs))
                .Damage(BrandTune::kMazjPct).TankDamage(BrandTune::kMazjPct).School(kSchoolArcane)
                .Spell(SPELL_BRAND_GATE_BURST).Weakened().Color(BossMechanics::Color::Purple).Tag(TAG_BRAND_MAZJ);
            if (Creature* portal = owner->SummonCreature(NPC_BRAND_PORTAL, at, TEMPSUMMON_TIMED_DESPAWN,
                BrandTune::kMazjWarnMs + kPortalLookMs))
            {
                portal->SetReactState(REACT_PASSIVE);
                portal->SetDisplayId(display, kBrandPortalScale);
                _portals.push_back(portal->GetGUID());
            }
            display = kDisplayPortalGold;
            turned = turned || NearOwner(owner, at);
        }
        if (turned)
            Turned(BRAND_MAZJ);
    }

    bool BrandDirector::FireZeth(Creature* owner, GuidVector& picked)
    {
        std::vector<Player*> const one = Pick(owner, 1);
        if (one.empty())
            return false;
        BombSpec bomb;
        bomb.auraSpell = SPELL_BRAND_BOMB;
        bomb.fuseMs = BrandTune::kZethFuseMs;
        bomb.radius = BrandTune::kZethRadius;
        bomb.pct = BrandTune::kZethPct;
        bomb.carrierPct = BrandTune::kZethCarrierPct;
        bomb.blastSpell = SPELL_BRAND_BOMB_BLAST;
        bomb.selfSpell = SPELL_BRAND_BOMB_SELF;
        bomb.tag = TAG_BRAND_ZETH;
        bomb.onBlast = [this](Player* carrier, Position const& at, BossMechanics::ResolveResult const&)
        {
            if (Creature* boss = carrier ? ObjectAccessor::GetCreature(*carrier, _owner) : nullptr;
                NearOwner(boss, at))
                Turned(BRAND_ZETH);
        };
        if (!_bombs.Arm(owner, one.front(), std::move(bomb)))
            return false;
        picked.push_back(one.front()->GetGUID());
        return true;
    }

    bool BrandDirector::FireKoro(Creature* owner, GuidVector& picked)
    {
        std::vector<Player*> const one = Pick(owner, 1);
        if (one.empty() || !_standards.Throw(owner, one.front()))
            return false;
        picked.push_back(one.front()->GetGUID());
        return true;
    }

    bool BrandDirector::FireTheri(Creature* owner, GuidVector& picked)
    {
        std::vector<Player*> const two = Pick(owner, 2);
        if (two.size() < 2)
            return false;
        auto made = std::make_unique<Chain>();
        DungeonKit::ChainSpec spec;
        spec.width = BrandTune::kTheriWidth;
        spec.life = Ms(BrandTune::kTheriLifeMs);
        spec.warn = Ms(BrandTune::kTheriWarnMs);
        spec.pct = BrandTune::kTheriPct;
        spec.tankPct = BrandTune::kTheriPct;
        spec.school = kSchoolFire;
        spec.spellId = SPELL_BRAND_CHAIN_HIT;
        spec.weakened = true;
        spec.tag = TAG_BRAND_THERI_CHAIN;
        spec.excludeAuras = { SPELL_BRAND_CHAIN_BOND };
        for (Player* p : two)
        {
            if (Aura* aura = owner->AddAura(SPELL_BRAND_CHAIN_BOND, p))
                aura->SetDuration(int32(BrandTune::kTheriLifeMs));
            made->players.push_back(p->GetGUID());
        }
        if (!made->chain.Start(owner, two[0], two[1], std::move(spec)))
        {
            EndChain(owner, *made);
            return false;
        }
        // The two run together (bots). In the hard mode phase they lay it across him instead: D10H's onFired.
        if (!_turn)
        {
            BossMechanics::Eligibility pair;
            pair.carriers.insert(two[0]->GetGUID());
            pair.carriers.insert(two[1]->GetGUID());
            Mechanic::Stack(owner, BossMechanics::Anchor(two[0]), BrandTune::kTheriTogetherYd,
                Ms(BrandTune::kTheriLifeMs)).Eligible(pair).Cluster(1).NoTelegraph().Tag(TAG_BRAND_THERI_PAIR);
        }
        // The look: a channel between two stalkers that keep to the two, so neither player's own casts are touched.
        std::array<Creature*, 2> ends{};
        for (std::size_t i = 0; i < 2; ++i)
            if (Creature* end = owner->SummonCreature(NPC_KIT_STALKER, two[i]->GetPosition(),
                TEMPSUMMON_TIMED_DESPAWN, BrandTune::kTheriLifeMs + kPortalLookMs))
            {
                end->SetReactState(REACT_PASSIVE);
                end->SetSpeed(MOVE_RUN, 2.f);
                end->GetMotionMaster()->MoveFollow(two[i], 0.f, 0.f);
                ends[i] = end;
            }
        if (ends[0] && ends[1])
            ends[0]->CastSpell(ends[1], SPELL_CHAIN_LOOK, true);
        made->endA = ends[0] ? ends[0]->GetGUID() : ObjectGuid::Empty;
        made->endB = ends[1] ? ends[1]->GetGUID() : ObjectGuid::Empty;
        picked = made->players;
        _chains.push_back(std::move(made));
        return true;
    }

    void BrandDirector::EndChain(Creature* owner, Chain& chain)
    {
        chain.chain.Stop(owner);
        for (ObjectGuid const& guid : { chain.endA, chain.endB })
            if (Creature* end = guid ? ObjectAccessor::GetCreature(*owner, guid) : nullptr)
                end->DespawnOrUnsummon();
        for (ObjectGuid const& guid : chain.players)
            if (Player* p = ObjectAccessor::GetPlayer(*owner, guid))
                p->RemoveAurasDueToSpell(SPELL_BRAND_CHAIN_BOND);
    }

    std::string BrandDirector::StateLine() const
    {
        std::optional<BrandSchedule::Fired> const due = _schedule.Due();
        return Acore::StringFormat("brands={:#04x} leased={} turning={} turned={:#04x} fired={} last={} next={:.1f} "
            "due={} pools={} marches={} bombs={} standards={} chains={}", _schedule.Held(), _leased ? 1 : 0,
            _turn ? 1 : 0, _turned, _fired, BrandName(_schedule.Last()), _schedule.NextBeatMs() / 1000.f,
            due ? BrandName(due->brand) : "-", _pools.Count(), _marches.size(), _bombs.Count(), _standards.Count(),
            _chains.size());
    }

    namespace
    {
        // The brand's Firesworn: everything it does is FireswornMarch's.
        struct npc_mcore_brand_firesworn : public ScriptedAI
        {
            explicit npc_mcore_brand_firesworn(Creature* c) : ScriptedAI(c)
            {
                me->SetReactState(REACT_PASSIVE);
                me->SetCombatMovement(false);
            }

            void DamageTaken(Unit* /*attacker*/, uint32& damage, DamageEffectType /*type*/,
                SpellSchoolMask /*school*/) override
            {
                if (FireswornMarch* march = FireswornMarch::Of(me))
                    march->Intercept(me, damage);
            }

            void AttackStart(Unit* /*who*/) override { }
            void MoveInLineOfSight(Unit* /*who*/) override { }
            void EnterEvadeMode(EvadeReason /*why*/) override { }       // its fight's end takes it away
            void UpdateAI(uint32 /*diff*/) override { NoAssist(me); }
        };

        bool HandleFire(ChatHandler* handler, std::string const& name)
        {
            if (!McTest::RequireMoltenCore(handler))
                return false;
            uint32 const brand = BrandOfKey(name);
            Player* const gm = handler->GetPlayer();
            ObjectGuid guid;
            BrandDirector* const director = BrandDirector::OnMap(gm->GetMap(), &guid);
            Creature* const owner = director ? ObjectAccessor::GetCreature(*gm, guid) : nullptr;
            if (brand >= kBrandCount || !owner)
            {
                handler->PSendSysMessage("{}", brand < kBrandCount
                    ? "No fight with a brand in force runs here (hold one with `.dbtest mc brands <mask>`, then pull)."
                    : "Unknown brand: kress, mohn, blaz, mazj, zeth, koro or theri.");
                return true;
            }
            handler->PSendSysMessage("{}: {}", BrandName(brand), director->Fire(owner, brand) ? "fired"
                : "nobody to pick");
            handler->PSendSysMessage("{}", director->StateLine());
            return true;
        }

        Acore::ChatCommands::ChatCommandTable const& FireCommands()
        {
            using namespace Acore::ChatCommands;
            static ChatCommandTable const commands =
            {
                { "", HandleFire, SEC_GAMEMASTER, Console::No },
            };
            return commands;
        }
    }
}

void AddSC_mcore_brands()
{
    using namespace MoltenCoreKit;
    RegisterDungeonReworkCreatureAI(npc_mcore_brand_firesworn, MoltenCoreRework::kInstanceScriptName);
    McTest::RegisterBoss("fire", FireCommands());
}
