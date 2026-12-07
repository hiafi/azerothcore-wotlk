/*
 * mod-dungeon-bosses, the shared dungeon kit: Turned's engine part (DungeonKitTurned.h; Dire Maul WP-KT-DM, F36).
 * The turn, release and all-turned end follow this repository's Arugal (Shadowfang Keep AR6) and Jin'do (Zul'Gurub
 * JD8) scripts; the unit hook follows the kit's spirit form catcher (DungeonKitSpirit.cpp).
 */

#include "DungeonKitTurned.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "Log.h"
#include "Map.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "SpellAuras.h"
#include "SpellMgr.h"
#include "StringFormat.h"
#include "UnitScript.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <mutex>

namespace DungeonKit
{
    namespace
    {
        // The auras the floor hook knows, process wide. Written under the mutex (at a pull), read lock-free by the
        // hook on every map thread: the percent is stored before the aura, the count last.
        std::size_t constexpr kFloorSlots = 8;

        struct FloorTable
        {
            std::mutex lock;
            std::array<std::atomic<uint32>, kFloorSlots> auras{};
            std::array<std::atomic<uint8>, kFloorSlots> pcts{};
            std::atomic<uint32> count{ 0 };
            std::atomic<bool> hookRegistered{ false };
            bool fullLogged = false;
        };

        FloorTable& Floors()
        {
            static FloorTable* table = new FloorTable();
            return *table;
        }

        bool Counts(Player const* p)
        {
            return p && p->IsInWorld() && p->IsAlive() && !p->IsGameMaster();
        }

        class dungeon_kit_turned_unitscript : public UnitScript
        {
        public:
            dungeon_kit_turned_unitscript() : UnitScript("dungeon_kit_turned_unitscript", true, { UNITHOOK_ON_DAMAGE })
            {
                Floors().hookRegistered = true;
            }

            void OnDamage(Unit* /*attacker*/, Unit* victim, uint32& damage) override
            {
                FloorTable& t = Floors();
                uint32 const n = t.count.load(std::memory_order_acquire);
                if (!n || !damage || !victim || !victim->IsPlayer() || !victim->IsInWorld() || !victim->IsCharmed())
                    return;
                for (uint32 i = 0; i < n && i < kFloorSlots; ++i)
                {
                    uint32 const aura = t.auras[i].load(std::memory_order_acquire);
                    if (!aura || !victim->HasAura(aura))
                        continue;
                    damage = FloorDamage(victim->GetHealth(), victim->GetMaxHealth(),
                        t.pcts[i].load(std::memory_order_acquire), damage);
                    return;
                }
            }
        };
    }

    void AddSC_dungeon_kit_turned()
    {
        static bool added = false;
        if (added)
            return;
        added = true;
        new dungeon_kit_turned_unitscript();
    }

    bool RegisterTurnedFloor(uint32 aura, uint8 pct)
    {
        if (!aura)
            return false;
        FloorTable& t = Floors();
        std::lock_guard<std::mutex> guard(t.lock);
        uint32 const n = t.count.load(std::memory_order_acquire);
        for (uint32 i = 0; i < n; ++i)
        {
            if (t.auras[i].load(std::memory_order_acquire) == aura)
            {
                t.pcts[i].store(pct, std::memory_order_release);
                return true;
            }
        }
        if (n >= kFloorSlots)
        {
            if (!t.fullLogged)
                LOG_ERROR(kLogCategory, "kit turned: the floor table is full ({} auras); aura {} has no floor", n,
                    aura);
            t.fullLogged = true;
            return false;
        }
        t.pcts[n].store(pct, std::memory_order_release);
        t.auras[n].store(aura, std::memory_order_release);
        t.count.store(n + 1, std::memory_order_release);
        return true;
    }

    void TurnedSet::Arm(Creature* owner, TurnedSpec spec)
    {
        _spec = std::move(spec);
        _turned.clear();
        _pollMs = 0;
        _allTurnedFired = false;
        if (!_spec.aura)
        {
            LOG_ERROR(kLogCategory, "{} {} turned: armed with no aura", _spec.dungeon, _spec.boss);
            return;
        }
        if (_spec.floor && _spec.releasePct)
        {
            RegisterTurnedFloor(_spec.aura, _spec.releasePct);
            if (!Floors().hookRegistered)
                LOG_ERROR(kLogCategory, "{} {} turned: the floor hook is not registered (call "
                    "DungeonKit::AddSC_dungeon_kit_turned at load): a hit may carry a turned player past the line",
                    _spec.dungeon, _spec.boss);
        }
        if (owner)
            LogMechanic(_spec.dungeon, _spec.boss, "turned-armed", Acore::StringFormat("aura={} release={}% fill={}% "
                "floor={}", _spec.aura, _spec.releasePct, _spec.fillPct, _spec.floor ? 1 : 0));
    }

    TurnResult TurnedSet::Turn(Creature* owner, Player* player)
    {
        TurnResult result = TurnResult::Turned;
        if (!owner || !Counts(player))
            result = TurnResult::NotAlive;
        else if (!_spec.aura || !sSpellMgr->GetSpellInfo(_spec.aura))
            result = TurnResult::NoSpell;
        else if (player->HasAura(_spec.aura))
            result = TurnResult::AlreadyTurned;
        if (result != TurnResult::Turned)
        {
            if (owner)
                LogMechanic(_spec.dungeon, _spec.boss, "turn-refused", Acore::StringFormat("player={} why={}",
                    player ? player->GetName() : "?", TurnResultName(result)));
            return result;
        }

        uint32 const health = player->GetHealth();
        uint32 const fill = FillTarget(health, player->GetMaxHealth(), _spec.fillPct);
        if (fill > health)
            player->SetHealth(fill);
        if (_spec.burstSpell && sSpellMgr->GetSpellInfo(_spec.burstSpell))
            player->CastSpell(player, _spec.burstSpell, true);
        owner->CastSpell(player, _spec.aura, true);
        if (!player->HasAura(_spec.aura))
        {
            LogMechanic(_spec.dungeon, _spec.boss, "turn-failed", Acore::StringFormat("player={} charmed={}",
                player->GetName(), player->IsCharmed() ? 1 : 0));
            return TurnResult::Failed;
        }
        _turned.insert(player->GetGUID());
        _allTurnedFired = false;
        LogMechanic(_spec.dungeon, _spec.boss, "turned", Acore::StringFormat("player={} turned={} health={}->{} "
            "charmed={}", player->GetName(), _turned.size(), health, player->GetHealth(), player->IsCharmed() ? 1 : 0));
        if (_spec.onTurn)
            _spec.onTurn(player);
        return TurnResult::Turned;
    }

    void TurnedSet::Erase(ObjectGuid guid)
    {
        _turned.erase(guid);
    }

    void TurnedSet::Release(Creature* owner, Player* player, TurnedRelease why)
    {
        if (!player)
            return;
        bool const had = _turned.count(player->GetGUID()) != 0;
        Erase(player->GetGUID());
        if (_spec.aura)
            player->RemoveAurasDueToSpell(_spec.aura);
        if (!had && why != TurnedRelease::FightEnd)
            return;
        if (owner)
            LogMechanic(_spec.dungeon, _spec.boss, "released", Acore::StringFormat("player={} why={} health={}/{} "
                "turned={}", player->GetName(), TurnedReleaseName(why), player->GetHealth(), player->GetMaxHealth(),
                _turned.size()));
        if (had && _spec.onRelease)
            _spec.onRelease(player, why);
    }

    void TurnedSet::ReleaseAll(Creature* owner, TurnedRelease why)
    {
        GuidSet const turned = _turned;
        for (ObjectGuid const& guid : turned)
        {
            Player* player = owner ? ObjectAccessor::GetPlayer(*owner, guid) : nullptr;
            if (player)
                Release(owner, player, why);
            else
            {
                Erase(guid);
                if (_spec.onRelease)
                    _spec.onRelease(nullptr, TurnedRelease::Left);
            }
        }
        // The sweep: anyone else on the map still wearing it (a turn this set lost, a reload mid-fight).
        if (owner && owner->IsInWorld() && _spec.aura)
            for (auto const& ref : owner->GetMap()->GetPlayers())
                if (Player* player = ref.GetSource())
                    if (player->HasAura(_spec.aura))
                    {
                        player->RemoveAurasDueToSpell(_spec.aura);
                        LogMechanic(_spec.dungeon, _spec.boss, "released", Acore::StringFormat("player={} why=sweep",
                            player->GetName()));
                    }
        _turned.clear();
        _allTurnedFired = false;
        _pollMs = 0;
    }

    void TurnedSet::KillTurned(Creature* owner)
    {
        if (!owner)
            return;
        std::vector<Player*> victims;
        for (ObjectGuid const& guid : _turned)
            if (Player* player = ObjectAccessor::GetPlayer(*owner, guid))
                victims.push_back(player);
        LogMechanic(_spec.dungeon, _spec.boss, "all-turned", Acore::StringFormat("players={}", victims.size()));
        for (Player* player : victims)
        {
            Release(owner, player, TurnedRelease::AllTurned);
            if (player->IsAlive())
                Unit::Kill(owner, player);
        }
    }

    std::vector<Player*> TurnedSet::FightPlayers(Creature* owner) const
    {
        if (_spec.fightPlayers)
            return _spec.fightPlayers(owner);
        std::vector<Player*> out;
        for (auto const& ref : owner->GetMap()->GetPlayers())
            if (Player* player = ref.GetSource(); Counts(player))
                out.push_back(player);
        return out;
    }

    void TurnedSet::Update(Creature* owner, uint32 diff)
    {
        if (!owner || !owner->IsInWorld() || !_spec.aura)
            return;
        _pollMs += diff;
        if (_pollMs < kPollMs)
            return;
        _pollMs = 0;

        GuidSet const turned = _turned;
        for (ObjectGuid const& guid : turned)
        {
            Player* player = ObjectAccessor::GetPlayer(*owner, guid);
            if (!player || !player->IsInWorld() || player->GetMap() != owner->GetMap())
            {
                Erase(guid);
                LogMechanic(_spec.dungeon, _spec.boss, "released", Acore::StringFormat("player={} why=left",
                    guid.ToString()));
                if (_spec.onRelease)
                    _spec.onRelease(nullptr, TurnedRelease::Left);
                continue;
            }
            if (!player->IsAlive())
            {
                Release(owner, player, TurnedRelease::Died);
                continue;
            }
            if (!player->HasAura(_spec.aura))
            {
                // Gone by other means: noticed, never re-applied.
                Erase(guid);
                LogMechanic(_spec.dungeon, _spec.boss, "released", Acore::StringFormat("player={} why=lost",
                    player->GetName()));
                if (_spec.onRelease)
                    _spec.onRelease(player, TurnedRelease::Lost);
                continue;
            }
            if (ShouldRelease(player->GetHealth(), player->GetMaxHealth(), _spec.releasePct))
                Release(owner, player, TurnedRelease::Health);
        }

        if (_turned.empty())
        {
            _allTurnedFired = false;
            return;
        }
        std::vector<Player*> const fight = FightPlayers(owner);
        uint32 living = 0;
        std::vector<Player*> turnedNow;
        for (Player* player : fight)
        {
            if (!player || !player->IsAlive())
                continue;
            ++living;
            if (_turned.count(player->GetGUID()))
                turnedNow.push_back(player);
        }
        if (!AllTurned(living, uint32(turnedNow.size())))
        {
            _allTurnedFired = false;
            return;
        }
        if (_allTurnedFired)
            return;
        _allTurnedFired = true;
        if (_spec.onAllTurned)
        {
            LogMechanic(_spec.dungeon, _spec.boss, "all-turned", Acore::StringFormat("players={} (script)",
                turnedNow.size()));
            _spec.onAllTurned(turnedNow);
        }
        else
            KillTurned(owner);
    }

    bool TurnedSet::IsTurned(Unit const* unit) const
    {
        return unit && _spec.aura && unit->HasAura(_spec.aura);
    }

    void TurnedSet::Describe(BossMechanics::Descriptor& d, int8 priority, BossMechanics::Who who,
        BossMechanics::Condition when) const
    {
        if (!_spec.aura)
            return;
        if (std::find(d.hostilePlayerAuras.begin(), d.hostilePlayerAuras.end(), _spec.aura)
            == d.hostilePlayerAuras.end())
            d.hostilePlayerAuras.push_back(_spec.aura);
        d.targets.push_back(BossMechanics::TargetEntry::HostilePlayers(priority, who, std::move(when)));
    }
}
