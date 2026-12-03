/*
 * mod-dungeon-bosses, the shared dungeon kit: spirit form's engine part (DungeonKitSpirit.h; Zul'Gurub WP KT-R,
 * HANDOFF section 3.2.1, F17) and the kit's raid hooks (AddSC_dungeon_kit_raid).
 */

#include "DungeonKitSpirit.h"
#include "AllMapScript.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitRaid.h"
#include "GameTime.h"
#include "Log.h"
#include "Map.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "StringFormat.h"
#include "UnitScript.h"
#include <algorithm>
#include <atomic>
#include <map>
#include <mutex>
#include <utility>

namespace DungeonKit
{
    namespace
    {
        // The armed catchers by instance key. A catcher is used only on its own map's thread (the unit hook fires on
        // the victim's map, the owner's AI updates there); the mutex guards the table between maps.
        struct Catchers
        {
            std::mutex lock;
            std::map<uint64, SpiritForm*> byInstance;
            std::atomic<uint32> armed{ 0 };
            std::atomic<bool> hookRegistered{ false };
        };

        Catchers& Table()
        {
            static Catchers* table = new Catchers();
            return *table;
        }

        uint64 NowMs()
        {
            return uint64(GameTime::GetGameTimeMS().count());
        }

        class dungeon_kit_spirit_unitscript : public UnitScript
        {
        public:
            dungeon_kit_spirit_unitscript() : UnitScript("dungeon_kit_spirit_unitscript", true, { UNITHOOK_ON_DAMAGE })
            {
                Table().hookRegistered = true;
            }

            void OnDamage(Unit* /*attacker*/, Unit* victim, uint32& damage) override
            {
                if (!Table().armed.load(std::memory_order_relaxed) || !victim || !victim->IsPlayer()
                    || !victim->IsInWorld())
                    return;
                SpiritForm* catcher = nullptr;
                {
                    std::lock_guard<std::mutex> guard(Table().lock);
                    auto it = Table().byInstance.find(RaidTest::KeyOf(victim->GetMap()));
                    if (it != Table().byInstance.end())
                        catcher = it->second;
                }
                if (catcher)
                    catcher->OnHit(victim->ToPlayer(), damage);
            }
        };

        class dungeon_kit_raid_mapscript : public AllMapScript
        {
        public:
            dungeon_kit_raid_mapscript()
                : AllMapScript("dungeon_kit_raid_mapscript", { ALLMAPHOOK_ON_DESTROY_INSTANCE })
            {
            }

            void OnDestroyInstance(MapInstanced* /*mapInstanced*/, Map* map) override
            {
                RaidTest::Forget(map);
            }
        };
    }

    SpiritForm::~SpiritForm()
    {
        // No player access: the map may be going away. The registry entry only.
        Unregister();
    }

    void SpiritForm::Unregister()
    {
        if (!_registered)
            return;
        std::lock_guard<std::mutex> guard(Table().lock);
        auto it = Table().byInstance.find(_key);
        if (it != Table().byInstance.end() && it->second == this)
        {
            Table().byInstance.erase(it);
            --Table().armed;
        }
        _registered = false;
    }

    void SpiritForm::Arm(Creature* owner, SpiritFormSpec spec, std::vector<ObjectGuid> targets)
    {
        if (!owner || !owner->IsInWorld())
            return;
        _spec = spec;
        _owner = owner->GetGUID();
        _targets = std::move(targets);
        _book.Arm(uint32(_targets.size()));
        if (!_registered)
        {
            _key = RaidTest::KeyOf(owner->GetMap());
            std::lock_guard<std::mutex> guard(Table().lock);
            auto [it, fresh] = Table().byInstance.emplace(_key, this);
            if (!fresh && it->second != this)
            {
                LOG_ERROR(kLogCategory, "{} {} spirit form: another catcher is armed in this instance, replaced",
                    _spec.dungeon, _spec.key);
                it->second = this;
            }
            else
                ++Table().armed;
            _registered = true;
        }
        if (!Table().hookRegistered)
            LOG_ERROR(kLogCategory, "{} {} spirit form armed but the unit hook is not registered (the loader must call "
                "AddSC_dungeon_kit_raid): deaths will not be caught", _spec.dungeon, _spec.key);
        LogMechanic(_spec.dungeon, _spec.key, "spirit-form", Acore::StringFormat("armed targets={} aura={} display={} "
            "max={}s", _targets.size(), _spec.ghostAura, _spec.displayId, _spec.maxGhostMs / 1000));
    }

    void SpiritForm::Disarm(Creature* owner)
    {
        std::vector<Raid::Key> const ghosts = _book.Disarm();
        for (Raid::Key k : ghosts)
            if (Player* p = owner ? ObjectAccessor::GetPlayer(*owner, ObjectGuid(k)) : nullptr)
                Restore(p);
        bool const was = _registered;
        Unregister();
        _pending.clear();
        _targets.clear();
        _pollMs = 0;
        if (was)
            LogMechanic(_spec.dungeon, _spec.key, "spirit-form", Acore::StringFormat("disarmed restored={}",
                ghosts.size()));
    }

    void SpiritForm::SetTargets(std::vector<ObjectGuid> targets)
    {
        _targets = std::move(targets);
        _book.SetTargets(uint32(_targets.size()));
    }

    void SpiritForm::OnHit(Player* victim, uint32& damage)
    {
        if (!victim || !_book.Armed())
            return;
        Raid::Key const k = victim->GetGUID().GetRawValue();
        if (_book.IsGhost(k))
        {
            damage = 0;                     // a ghost cannot be hit by anything
            return;
        }
        if (damage < victim->GetHealth() || !victim->IsAlive() || victim->IsGameMaster())
            return;
        if (canCatch && !canCatch(victim))
            return;
        Raid::CatchResult const r = _book.Catch(k, NowMs());
        if (r != Raid::CatchResult::Caught)
        {
            if (r == Raid::CatchResult::NoTarget)
                LogMechanic(_spec.dungeon, _spec.key, "spirit-form", Acore::StringFormat("no-spirit player={} (a "
                    "death)", victim->GetName()));
            return;
        }
        damage = victim->GetHealth() > 1 ? victim->GetHealth() - 1 : 0;
        if (_spec.ghostAura)
            victim->AddAura(_spec.ghostAura, victim);
        if (_spec.displayId)
            victim->SetDisplayId(_spec.displayId);
        _pending.push_back(victim->GetGUID());
        LogMechanic(_spec.dungeon, _spec.key, "spirit-form", Acore::StringFormat("caught player={} ghosts={} free={}",
            victim->GetName(), _book.Ghosts(), _book.Free()));
        if (onCaught)
            onCaught(victim);
    }

    void SpiritForm::Restore(Player* p) const
    {
        if (_spec.ghostAura)
            p->RemoveAurasDueToSpell(_spec.ghostAura);
        if (_spec.displayId && p->GetDisplayId() == _spec.displayId)
            p->RestoreDisplayId();
    }

    void SpiritForm::Update(Creature* owner, uint32 diff)
    {
        if (!owner || !_book.Armed())
            return;
        _pollMs += diff;
        if (_pollMs < kPollMs)
            return;
        _pollMs = 0;

        // The teleports of the newly caught (outside the damage call).
        for (ObjectGuid const& g : _pending)
            if (Player* p = ObjectAccessor::GetPlayer(*owner, g))
                if (_spec.teleport && _book.IsGhost(g.GetRawValue()))
                    p->NearTeleportTo(_spec.entry.GetPositionX(), _spec.entry.GetPositionY(),
                        _spec.entry.GetPositionZ(), _spec.entry.GetOrientation());
        _pending.clear();

        uint64 const now = NowMs();
        for (Raid::Key k : _book.Overdue(now, _spec.maxGhostMs))
        {
            _book.Drop(k);
            Player* p = ObjectAccessor::GetPlayer(*owner, ObjectGuid(k));
            if (!p)
                continue;
            Restore(p);
            LogMechanic(_spec.dungeon, _spec.key, "spirit-form", Acore::StringFormat("expired player={} after {}s",
                p->GetName(), _spec.maxGhostMs / 1000));
            if (p->IsAlive())
                Unit::Kill(owner, p);
            if (onExpired)
                onExpired(p);
        }

        for (Raid::Key k : _book.GhostList())
        {
            Player* p = ObjectAccessor::GetPlayer(*owner, ObjectGuid(k));
            if (!p || !p->IsInWorld() || p->GetMap() != owner->GetMap())
            {
                _book.Drop(k);              // logged out or left: the reservation is freed, no spirit spent
                LogMechanic(_spec.dungeon, _spec.key, "spirit-form", Acore::StringFormat("dropped guid={} (gone)",
                    ObjectGuid(k).ToString()));
                continue;
            }
            if (_spec.displayId && p->GetDisplayId() != _spec.displayId)
                p->SetDisplayId(_spec.displayId);
            if (_spec.ghostAura && !p->HasAura(_spec.ghostAura))
                p->AddAura(_spec.ghostAura, p);
            if (p->IsBeingTeleported())
                continue;

            Creature* reached = nullptr;
            for (ObjectGuid const& t : _targets)
            {
                Creature* c = ObjectAccessor::GetCreature(*owner, t);
                if (c && c->IsAlive() && p->GetExactDist(c) <= _spec.raiseRadiusYd)
                {
                    reached = c;
                    break;
                }
            }
            if (!reached)
                continue;

            _book.Raise(k);
            _targets.erase(std::remove(_targets.begin(), _targets.end(), reached->GetGUID()), _targets.end());
            _book.SetTargets(uint32(_targets.size()));
            Restore(p);
            p->SetFullHealth();
            LogMechanic(_spec.dungeon, _spec.key, "spirit-form", Acore::StringFormat("raised player={} by={} left={}",
                p->GetName(), reached->GetGUID().ToString(), _targets.size()));
            if (onRaised)
                onRaised(p, reached);
        }
    }
}

void AddSC_dungeon_kit_raid()
{
    new DungeonKit::dungeon_kit_spirit_unitscript();
    new DungeonKit::dungeon_kit_raid_mapscript();
}
