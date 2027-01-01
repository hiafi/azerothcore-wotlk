/*
 * mod-dungeon-bosses, the shared dungeon kit: the Shared Dream's engine part (DungeonKitDream.h; Wailing Caverns
 * WP-KT-WC, F14-F17, F21, F35). The release set and its sweep follow the kit's TurnedSet (Dire Maul KT-DM), the jobs
 * the kit's ObjectJobs and DwellSoaks; the process-wide aura table and the PlayerScript follow the kit's Turned floor
 * hook. All of it is this repository's own code; no other core's.
 */

#include "DungeonKitDream.h"
#include "Creature.h"
#include "CreatureScript.h"
#include "DungeonKit.h"
#include "GameObject.h"
#include "GameTime.h"
#include "Log.h"
#include "Map.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "PlayerScript.h"
#include "Spell.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include "WorldSession.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <mutex>
#include <string>

namespace DungeonKit
{
    static_assert(uint8(EvadeKind::NoHostiles) == uint8(CreatureAI::EVADE_REASON_NO_HOSTILES)
        && uint8(EvadeKind::Boundary) == uint8(CreatureAI::EVADE_REASON_BOUNDARY)
        && uint8(EvadeKind::SequenceBreak) == uint8(CreatureAI::EVADE_REASON_SEQUENCE_BREAK)
        && uint8(EvadeKind::NoPath) == uint8(CreatureAI::EVADE_REASON_NO_PATH)
        && uint8(EvadeKind::Other) == uint8(CreatureAI::EVADE_REASON_OTHER),
        "EvadeKind must mirror CreatureAI::EvadeReason");
    static_assert(kAwakePhase == PHASEMASK_NORMAL, "the awake world is the normal phase");

    namespace
    {
        // ------------------------------------------------------------------------------------------------------------
        // The process-wide aura table: written under the mutex (at a pull), read lock-free by the sweeps on every
        // map thread (the id is stored before the count).
        // ------------------------------------------------------------------------------------------------------------
        std::size_t constexpr kDreamSlots = 8;
        std::size_t constexpr kOverlaySlots = 16;

        struct DreamTable
        {
            std::mutex lock;
            std::array<std::atomic<uint32>, kDreamSlots> dreams{};
            std::array<std::atomic<uint32>, kOverlaySlots> overlays{};
            std::atomic<uint32> dreamCount{ 0 };
            std::atomic<uint32> overlayCount{ 0 };
            bool fullLogged = false;
        };

        DreamTable& Table()
        {
            static DreamTable* table = new DreamTable();
            return *table;
        }

        template <std::size_t N>
        bool AddSlot(std::array<std::atomic<uint32>, N>& slots, std::atomic<uint32>& count, uint32 id, bool& logged)
        {
            if (!id)
                return true;
            uint32 const n = count.load(std::memory_order_acquire);
            for (uint32 i = 0; i < n; ++i)
                if (slots[i].load(std::memory_order_acquire) == id)
                    return true;
            if (n >= N)
            {
                if (!logged)
                    LOG_ERROR(kLogCategory, "kit dream: the aura table is full; aura {} is not swept", id);
                logged = true;
                return false;
            }
            slots[n].store(id, std::memory_order_release);
            count.store(n + 1, std::memory_order_release);
            return true;
        }

        bool Counts(Player const* p)
        {
            return p && p->IsInWorld() && p->IsAlive() && !p->IsGameMaster();
        }

        // A bot (no session, or its socket closed): the kit's ObjectJobs rule.
        bool IsBot(Player const* p)
        {
            WorldSession* session = p ? p->GetSession() : nullptr;
            return !session || session->IsSocketClosed();
        }

        uint64 NowMs()
        {
            return uint64(GameTime::GetGameTimeMS().count());
        }

        uint32 Ms(Milliseconds d)
        {
            return static_cast<uint32>(std::max<int64>(0, d.count()));
        }

        // The portal order's role: the registry's provider (Tank, Healer), damage split by melee.
        PortalRole RoleOf(Creature const* owner, Player const* p)
        {
            BossMechanics::Role const r = BossMechanics::GetRoleProvider().Get(owner, p);
            if (r == BossMechanics::Role::Tank)
                return PortalRole::Tank;
            if (r == BossMechanics::Role::Healer)
                return PortalRole::Healer;
            return BossMechanics::IsMeleeDamageDealer(p) ? PortalRole::Melee : PortalRole::Ranged;
        }

        void CastIfKnown(Player* p, uint32 spellId)
        {
            if (p && spellId && sSpellMgr->GetSpellInfo(spellId))
                p->CastSpell(p, spellId, true);
        }

        // The dream sweeps: login, logout (before the save), a map change, a death.
        class dungeon_kit_dream_playerscript : public PlayerScript
        {
        public:
            dungeon_kit_dream_playerscript() : PlayerScript("dungeon_kit_dream_playerscript", { PLAYERHOOK_ON_LOGIN,
                PLAYERHOOK_ON_BEFORE_LOGOUT, PLAYERHOOK_ON_MAP_CHANGED, PLAYERHOOK_ON_PLAYER_JUST_DIED })
            {
            }

            void OnPlayerLogin(Player* player) override { StripDream(player, "login"); }
            void OnPlayerBeforeLogout(Player* player) override { StripDream(player, "logout"); }
            void OnPlayerMapChanged(Player* player) override { StripDream(player, "map-change"); }
            void OnPlayerJustDied(Player* player) override { StripDream(player, "died"); }
        };

        // The carried unit (the Fragment): passive, no regeneration, an evade only stops combat (no refill, no walk
        // home). CarriedUnit's poll holds its health down as well.
        struct npc_dungeon_kit_carried_unit : public CreatureAI
        {
            explicit npc_dungeon_kit_carried_unit(Creature* creature) : CreatureAI(creature)
            {
                Calm();
            }

            void InitializeAI() override { Calm(); }
            void Reset() override { Calm(); }
            void MoveInLineOfSight(Unit* /*who*/) override { }
            void AttackStart(Unit* /*who*/) override { }
            void UpdateAI(uint32 /*diff*/) override { }
            void EnterEvadeMode(EvadeReason /*why*/) override { me->CombatStop(true); }
            void OnCharmed(bool /*apply*/) override { }

        private:
            void Calm()
            {
                me->SetReactState(REACT_PASSIVE);
                me->SetRegeneratingHealth(false);
            }
        };
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The aura table, the sweeps, the scripts
    // ----------------------------------------------------------------------------------------------------------------
    bool RegisterDreamAuras(uint32 dreamingAura, std::vector<uint32> const& overlays)
    {
        DreamTable& t = Table();
        std::lock_guard<std::mutex> guard(t.lock);
        bool ok = AddSlot(t.dreams, t.dreamCount, dreamingAura, t.fullLogged);
        for (uint32 const o : overlays)
            ok = AddSlot(t.overlays, t.overlayCount, o, t.fullLogged) && ok;
        return ok;
    }

    bool IsDreaming(Unit const* unit)
    {
        if (!unit)
            return false;
        Unit const* who = unit;
        if (!unit->IsPlayer())
            if (Player const* owner = unit->GetCharmerOrOwnerPlayerOrPlayerItself())
                who = owner;
        DreamTable& t = Table();
        uint32 const n = t.dreamCount.load(std::memory_order_acquire);
        for (uint32 i = 0; i < n && i < kDreamSlots; ++i)
            if (uint32 const aura = t.dreams[i].load(std::memory_order_acquire); aura && who->HasAura(aura))
                return true;
        return false;
    }

    bool StripDream(Player* player, char const* why)
    {
        if (!player)
            return false;
        DreamTable& t = Table();
        bool removed = false;
        uint32 const nd = t.dreamCount.load(std::memory_order_acquire);
        for (uint32 i = 0; i < nd && i < kDreamSlots; ++i)
            if (uint32 const aura = t.dreams[i].load(std::memory_order_acquire); aura && player->HasAura(aura))
            {
                player->RemoveAurasDueToSpell(aura);
                removed = true;
            }
        uint32 const no = t.overlayCount.load(std::memory_order_acquire);
        for (uint32 i = 0; i < no && i < kOverlaySlots; ++i)
            if (uint32 const aura = t.overlays[i].load(std::memory_order_acquire); aura && player->HasAura(aura))
            {
                player->RemoveAurasDueToSpell(aura);
                removed = true;
            }
        if (removed)
            LOG_INFO(kLogCategory, "kit dream strip player={} why={}", player->GetName(), why ? why : "?");
        return removed;
    }

    void AddSC_dungeon_kit_dream()
    {
        static bool added = false;
        if (added)
            return;
        added = true;
        new dungeon_kit_dream_playerscript();
        new GenericCreatureScript<npc_dungeon_kit_carried_unit>(kCarriedUnitScript);
    }

    BossMechanics::Eligibility SideEligibility(DreamSide side, uint32 dreamingAura, BossMechanics::Eligibility base)
    {
        if (!dreamingAura)
            return base;
        switch (side)
        {
            case DreamSide::Dream:
                if (!base.auraSpell)
                {
                    base.auraSpell = dreamingAura;
                    base.minStacks = std::max<uint8>(1, base.minStacks);
                }
                break;
            case DreamSide::Awake:
                if (std::find(base.excludeAuras.begin(), base.excludeAuras.end(), dreamingAura)
                    == base.excludeAuras.end())
                    base.excludeAuras.push_back(dreamingAura);
                break;
            default:
                break;
        }
        return base;
    }

    void ApplySide(BossMechanics::MechanicRef& ref, DreamSide side, uint32 dreamingAura, uint32 dreamPhase,
        BossMechanics::Eligibility base)
    {
        ref.Eligible(SideEligibility(side, dreamingAura, std::move(base)));
        ref.PhaseMask(SidePhaseMask(side, dreamPhase));     // mod-boss-mechanics BM-W1 (F18)
    }

    // ----------------------------------------------------------------------------------------------------------------
    // "Side" and "present" (Sunken Temple KT-ST, rule 146)
    // ----------------------------------------------------------------------------------------------------------------
    DreamSide SideOf(Unit const* unit)
    {
        return SideOf(IsDreaming(unit));
    }

    bool IsPresent(Creature const* owner, Player const* player)
    {
        if (!owner || !player)
            return false;
        PresenceSeen seen;
        seen.sameMap = player->IsInWorld() && owner->IsInWorld() && player->GetMap() == owner->GetMap();
        seen.alive = player->IsAlive();
        seen.gameMaster = player->IsGameMaster();
        return Present(seen);
    }

    SideCount CountSides(Creature const* owner, float withinYd)
    {
        SideCount count;
        if (!owner || !owner->IsInWorld())
            return count;
        for (auto const& ref : owner->GetMap()->GetPlayers())
        {
            Player* player = ref.GetSource();
            if (!IsPresent(owner, player) || (withinYd > 0.f && owner->GetExactDist2d(player) > withinYd))
                continue;
            count.Add(SideOf(player));
        }
        return count;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // F49: a hit in both worlds (moved from Wailing Caverns Cobrahn's and Anacondra's HitBothWorlds, same shape)
    // ----------------------------------------------------------------------------------------------------------------
    BossMechanics::MechanicHandle HitBothWorlds(Unit* owner, GuidSet const& targets, BothWorldsHitSpec const& spec)
    {
        Creature* me = owner ? owner->ToCreature() : nullptr;
        if (!me || !me->IsInWorld())
            return {};
        GuidSet found;
        BothWorldsReach reach;
        for (ObjectGuid const& guid : targets)
        {
            Player* player = ObjectAccessor::GetPlayer(*me, guid);
            if (!IsPresent(me, player))
                continue;
            found.insert(guid);
            reach.Add(me->GetExactDist2d(player), player->GetPositionZ() - me->GetPositionZ());
        }
        if (found.empty())
            return {};
        BossMechanics::Eligibility who;
        who.carriers = found;
        BossMechanics::MechanicRef ref = Mechanic::RunOut(me, nullptr, reach.radiusYd, Milliseconds(0));
        ref.Targets(found).From(BossMechanics::MeasuredFrom::Owner).NoTelegraph().ZTolerance(reach.zToleranceYd)
            .Damage(spec.pct).TankDamage(spec.tankPct >= 0.f ? spec.tankPct : spec.pct).School(spec.school)
            .Spell(spec.spellId).Tag(spec.tag);
        if (spec.weakened)
            ref.Weakened();
        ApplySide(ref, DreamSide::Both, spec.dreamingAura, spec.dreamPhase, std::move(who));
        return ref.Handle();
    }

    BossMechanics::MechanicHandle HitBothWorlds(Unit* owner, GuidSet const& targets, float pct, uint32 spellId,
        uint8 school, uint32 tag, uint32 dreamingAura, uint32 dreamPhase)
    {
        BothWorldsHitSpec spec;
        spec.pct = pct;
        spec.school = school;
        spec.spellId = spellId;
        spec.tag = tag;
        spec.dreamingAura = dreamingAura;
        spec.dreamPhase = dreamPhase;
        return HitBothWorlds(owner, targets, spec);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // DreamWorld
    // ----------------------------------------------------------------------------------------------------------------
    void DreamWorld::Arm(Creature* owner, DreamSpec spec)
    {
        _spec = std::move(spec);
        if (_spec.overlay && std::find(_spec.overlays.begin(), _spec.overlays.end(), _spec.overlay)
            == _spec.overlays.end())
            _spec.overlays.push_back(_spec.overlay);
        _pollMs = 0;
        _holdLogged = false;
        if (!_spec.aura)
        {
            LOG_ERROR(kLogCategory, "{} {} dream: armed with no aura", _spec.dungeon, _spec.boss);
            return;
        }
        RegisterDreamAuras(_spec.aura, _spec.overlays);
        if (owner)
            LogMechanic(_spec.dungeon, _spec.boss, "dream-armed", Acore::StringFormat("aura={} overlay={} phase={} "
                "limit={}ms", _spec.aura, _spec.overlay, _spec.phaseMask, Ms(_spec.limit)));
    }

    DreamEnter DreamWorld::Enter(Creature* owner, Player* player, std::optional<Milliseconds> limit)
    {
        DreamEnter result = DreamEnter::Entered;
        if (!_spec.aura)
            result = DreamEnter::NotArmed;
        else if (!owner || !owner->IsInWorld() || !Counts(player) || player->GetMap() != owner->GetMap())
            result = DreamEnter::NotAlive;
        else if (!sSpellMgr->GetSpellInfo(_spec.aura))
            result = DreamEnter::NoSpell;
        else if (player->HasAura(_spec.aura))
            result = DreamEnter::AlreadyDreaming;
        if (result != DreamEnter::Entered)
        {
            if (owner)
                LogMechanic(_spec.dungeon, _spec.boss, "dream-enter-refused", Acore::StringFormat("player={} why={}",
                    player ? player->GetName() : "?", DreamEnterName(result)));
            return result;
        }

        player->CastSpell(player, _spec.aura, true);
        if (!player->HasAura(_spec.aura))
        {
            LogMechanic(_spec.dungeon, _spec.boss, "dream-enter-failed", Acore::StringFormat("player={} phase={}",
                player->GetName(), player->GetPhaseMask()));
            return DreamEnter::Failed;
        }
        CastIfKnown(player, _spec.overlay);
        CastIfKnown(player, _spec.enterLook);
        Dreamer d;
        d.enteredMs = NowMs();
        d.limitMs = Ms(limit.value_or(_spec.limit));
        _dreamers[player->GetGUID()] = d;
        LogMechanic(_spec.dungeon, _spec.boss, "dream-enter", Acore::StringFormat("player={} phase={} dreamers={} "
            "limit={}ms", player->GetName(), player->GetPhaseMask(), _dreamers.size(), d.limitMs));
        if (_spec.onEnter)
            _spec.onEnter(player);
        return DreamEnter::Entered;
    }

    void DreamWorld::Remove(Player* player)
    {
        if (!player)
            return;
        if (_spec.aura)
            player->RemoveAurasDueToSpell(_spec.aura);
        for (uint32 const o : _spec.overlays)
            player->RemoveAurasDueToSpell(o);
    }

    void DreamWorld::Erase(ObjectGuid guid)
    {
        _dreamers.erase(guid);
    }

    void DreamWorld::Woke(Creature* owner, Player* player, ObjectGuid guid, DreamWake why)
    {
        if (owner)
            LogMechanic(_spec.dungeon, _spec.boss, "dream-wake", Acore::StringFormat("player={} why={} dreamers={}",
                player ? player->GetName() : guid.ToString(), DreamWakeName(why), _dreamers.size()));
        if (_spec.onWake)
            _spec.onWake(player, guid, why);
    }

    bool DreamWorld::Wake(Creature* owner, Player* player, DreamWake why)
    {
        if (!player)
            return false;
        bool const listed = _dreamers.count(player->GetGUID()) != 0;
        bool const marked = _spec.aura && player->HasAura(_spec.aura);
        if (!listed && !marked)
            return false;
        Remove(player);
        if (CleanWake(why) && player->IsAlive())
            CastIfKnown(player, _spec.wakeLook);
        Erase(player->GetGUID());
        Woke(owner, player, player->GetGUID(), why);
        return true;
    }

    void DreamWorld::WakeAll(Creature* owner, DreamWake why)
    {
        std::vector<ObjectGuid> guids;
        guids.reserve(_dreamers.size());
        for (auto const& [guid, d] : _dreamers)
            guids.push_back(guid);
        for (ObjectGuid const& guid : guids)
        {
            Player* player = owner ? ObjectAccessor::GetPlayer(*owner, guid) : nullptr;
            if (player && player->IsInWorld() && player->GetMap() == owner->GetMap())
                Wake(owner, player, why);
            else
            {
                Erase(guid);
                Woke(owner, nullptr, guid, DreamWake::Left);
            }
        }
        _dreamers.clear();
    }

    void DreamWorld::ReleaseAll(Creature* owner, DreamWake why)
    {
        WakeAll(owner, why);
        // The sweep: anyone else on the map still wearing a dream aura (a dreamer this set lost, a reload mid-fight).
        if (owner && owner->IsInWorld())
            for (auto const& ref : owner->GetMap()->GetPlayers())
                if (Player* player = ref.GetSource())
                    StripDream(player, "release-sweep");
        _pollMs = 0;
        _holdLogged = false;
    }

    void DreamWorld::Update(Creature* owner, uint32 diff)
    {
        if (!owner || !owner->IsInWorld() || !_spec.aura)
            return;
        _pollMs += diff;
        if (_pollMs < kPollMs)
            return;
        _pollMs = 0;
        uint64 const now = NowMs();

        std::vector<ObjectGuid> guids;
        guids.reserve(_dreamers.size());
        for (auto const& [guid, d] : _dreamers)
            guids.push_back(guid);
        for (ObjectGuid const& guid : guids)
        {
            auto it = _dreamers.find(guid);
            if (it == _dreamers.end())
                continue;
            Player* player = ObjectAccessor::GetPlayer(*owner, guid);
            DreamerSeen seen;
            seen.found = player != nullptr;
            seen.sameMap = player && player->IsInWorld() && player->GetMap() == owner->GetMap();
            seen.alive = player && player->IsAlive();
            seen.hasAura = player && player->HasAura(_spec.aura);
            seen.leftMs = DreamLeftMs(it->second.enteredMs, now, it->second.limitMs);
            std::optional<DreamWake> const step = DreamerStep(seen);
            if (!step)
                continue;
            switch (*step)
            {
                case DreamWake::Left:
                    Erase(guid);
                    Woke(owner, nullptr, guid, DreamWake::Left);
                    break;
                case DreamWake::Timer:
                    Wake(owner, player, DreamWake::Timer);
                    break;
                default:            // Died, Lost: the aura is gone already; the overlay goes with it
                    Remove(player);
                    Erase(guid);
                    Woke(owner, player, guid, *step);
                    break;
            }
        }

        // An overlay left without Dreaming (a death, a GM's removal): swept.
        for (auto const& ref : owner->GetMap()->GetPlayers())
        {
            Player* player = ref.GetSource();
            if (!player || player->HasAura(_spec.aura))
                continue;
            for (uint32 const o : _spec.overlays)
                if (player->HasAura(o))
                    player->RemoveAurasDueToSpell(o);
        }
    }

    void DreamWorld::SetOverlay(Creature* owner, uint32 overlay)
    {
        if (overlay && std::find(_spec.overlays.begin(), _spec.overlays.end(), overlay) == _spec.overlays.end())
        {
            _spec.overlays.push_back(overlay);
            RegisterDreamAuras(0, { overlay });
        }
        _spec.overlay = overlay;
        uint32 swapped = 0;
        if (owner && owner->IsInWorld())
            for (auto const& [guid, d] : _dreamers)
                if (Player* player = ObjectAccessor::GetPlayer(*owner, guid))
                {
                    for (uint32 const o : _spec.overlays)
                        if (o != overlay)
                            player->RemoveAurasDueToSpell(o);
                    if (overlay && !player->HasAura(overlay))
                        CastIfKnown(player, overlay);
                    ++swapped;
                }
        if (owner)
            LogMechanic(_spec.dungeon, _spec.boss, "dream-look", Acore::StringFormat("overlay={} swapped={}", overlay,
                swapped));
    }

    bool DreamWorld::IsDreaming(Unit const* unit) const
    {
        return unit && _dreamers.count(unit->GetGUID()) != 0;
    }

    GuidSet DreamWorld::Dreamers() const
    {
        GuidSet out;
        for (auto const& [guid, d] : _dreamers)
            out.insert(guid);
        return out;
    }

    uint32 DreamWorld::LeftMs(ObjectGuid player) const
    {
        auto it = _dreamers.find(player);
        if (it == _dreamers.end())
            return kNoDreamLimit;
        return DreamLeftMs(it->second.enteredMs, NowMs(), it->second.limitMs);
    }

    uint32 DreamWorld::LivingDreamers(Creature const* owner) const
    {
        if (!owner || !owner->IsInWorld() || !_spec.aura)
            return 0;
        uint32 n = 0;
        for (auto const& ref : owner->GetMap()->GetPlayers())
            if (Player* player = ref.GetSource(); Counts(player) && player->HasAura(_spec.aura))
                ++n;
        return n;
    }

    bool DreamWorld::HoldsEvade(Creature* owner, CreatureAI::EvadeReason why)
    {
        if (!owner)
            return false;
        uint32 const living = LivingDreamers(owner);
        bool const hold = DungeonKit::HoldsEvade(EvadeKind(uint8(why)), living, owner->IsAlive());
        if (!hold)
        {
            _holdLogged = false;
            return false;
        }
        // Nobody awake to fight: stand still (no swing at, no chase of an unseen victim) until a dreamer wakes.
        if (owner->GetVictim())
            owner->AttackStop();
        if (owner->GetMotionMaster()->GetCurrentMovementGeneratorType() == CHASE_MOTION_TYPE)
        {
            owner->GetMotionMaster()->Clear(false);
            owner->StopMoving();
        }
        if (!_holdLogged)
            LogMechanic(_spec.dungeon, _spec.boss, "dream-hold", Acore::StringFormat("why={} dreamers={} hp={}",
                kEvadeKindNames[uint8(why) < kEvadeKindNames.size() ? uint8(why) : 4], living,
                uint32(owner->GetHealthPct())));
        _holdLogged = true;
        return true;
    }

    bool DreamWorld::Holding(Creature const* owner) const
    {
        return owner && owner->IsAlive() && owner->IsEngaged() && !owner->GetVictim() && LivingDreamers(owner) > 0;
    }

    Creature* DreamWorld::SummonDream(Creature* owner, uint32 entry, Position const& at, uint32 mask,
        TempSummonType type, uint32 despawnMs) const
    {
        if (!owner || !owner->IsInWorld() || !entry)
            return nullptr;
        TempSummon* summon = owner->SummonCreature(entry, at, type, despawnMs);
        if (!summon)
        {
            LogMechanic(_spec.dungeon, _spec.boss, "dream-summon-failed", Acore::StringFormat("entry={}", entry));
            return nullptr;
        }
        summon->SetPhaseMask(mask ? mask : _spec.phaseMask, true);
        return summon;
    }

    GameObject* DreamWorld::SummonDreamObject(Creature* owner, uint32 entry, Position const& at, uint32 mask,
        uint32 lifeSec) const
    {
        if (!owner || !owner->IsInWorld() || !entry)
            return nullptr;
        float const o = at.GetOrientation();
        GameObject* go = owner->SummonGameObject(entry, at.GetPositionX(), at.GetPositionY(), at.GetPositionZ(), o,
            0.f, 0.f, std::sin(o / 2.f), std::cos(o / 2.f), lifeSec);
        if (!go)
        {
            LogMechanic(_spec.dungeon, _spec.boss, "dream-object-failed", Acore::StringFormat("entry={}", entry));
            return nullptr;
        }
        go->SetPhaseMask(mask ? mask : _spec.phaseMask, true);
        return go;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // DreamPortal
    // ----------------------------------------------------------------------------------------------------------------
    bool DreamPortal::Open(Creature* owner, GameObject* portal, DreamPortalSpec spec)
    {
        if (!owner || !owner->IsInWorld() || !portal || !portal->IsInWorld() || IsOpen())
        {
            LogMechanic(spec.dungeon, spec.boss, (std::string(spec.name) + "-refused").c_str(),
                Acore::StringFormat("open={} object={}", IsOpen() ? 1 : 0, portal ? portal->GetEntry() : 0));
            return false;
        }
        ObjectJobSpec job;
        job.useSpell = spec.useSpell;
        job.doneAura = spec.doneAura;
        job.useRangeYd = spec.useRangeYd;
        job.anchorEntry = spec.bots ? spec.anchorEntry : 0;
        job.radius = spec.radius;
        job.dwell = spec.dwell;
        job.draw = spec.draw;
        job.color = spec.color;
        job.tag = spec.tag;
        if (spec.mustMeet)
            job.configure = [](BossMechanics::MechanicRef& ref) { ref.MustMeet(); };
        job.botCarriers = [this](Creature* o) { return BotOrder(o); };
        job.closeOnDone = false;            // open for the next taker until the places are spent (rule 77)
        job.lockOnClose = true;
        job.onDone = [this](Player* taker, GameObject* /*object*/)
        {
            if (taker)
                _pending.push_back(taker->GetGUID());
        };
        job.dungeon = spec.dungeon;
        job.boss = spec.boss;
        job.name = spec.name;
        _spec = std::move(spec);
        _jobId = _jobs.Open(owner, portal, std::move(job));
        if (!_jobId)
            return false;
        _portal = portal->GetGUID();
        _summoned = false;
        _named = false;
        _msOpen = 0;
        _taken = 0;
        _pending.clear();
        LogMechanic(_spec.dungeon, _spec.boss, (std::string(_spec.name) + "-opened").c_str(),
            Acore::StringFormat("places={} open={}ms humansFirst={}ms bots={} at=({:.1f}, {:.1f}, {:.1f})",
                _spec.places, Ms(_spec.open), Ms(_spec.humansFirst), _spec.bots && _spec.anchorEntry ? 1 : 0,
                portal->GetPositionX(), portal->GetPositionY(), portal->GetPositionZ()));
        return true;
    }

    GameObject* DreamPortal::OpenAt(Creature* owner, uint32 goEntry, Position const& at, DreamPortalSpec spec)
    {
        if (!owner || !owner->IsInWorld() || IsOpen())
            return nullptr;
        float const o = at.GetOrientation();
        GameObject* go = owner->SummonGameObject(goEntry, at.GetPositionX(), at.GetPositionY(), at.GetPositionZ(), o,
            0.f, 0.f, std::sin(o / 2.f), std::cos(o / 2.f), 3600);
        if (!go)
        {
            LogMechanic(spec.dungeon, spec.boss, (std::string(spec.name) + "-summon-failed").c_str(),
                Acore::StringFormat("entry={}", goEntry));
            return nullptr;
        }
        if (!Open(owner, go, std::move(spec)))
        {
            go->DespawnOrUnsummon();
            return nullptr;
        }
        _summoned = true;
        return go;
    }

    uint32 DreamPortal::PlacesLeft() const
    {
        return IsOpen() ? DungeonKit::PlacesLeft(_spec.places, _taken) : 0;
    }

    std::vector<ObjectGuid> DreamPortal::BotOrder(Creature* owner) const
    {
        std::vector<ObjectGuid> out;
        GameObject* portal = owner ? ObjectAccessor::GetGameObject(*owner, _portal) : nullptr;
        if (!portal || !_spec.bots)
            return out;
        std::vector<PortalCandidate> all;
        Unit const* victim = owner->GetVictim();
        for (auto const& ref : owner->GetMap()->GetPlayers())
        {
            Player* p = ref.GetSource();
            if (!Counts(p))
                continue;
            PortalCandidate c;
            c.guid = p->GetGUID().GetRawValue();
            c.role = RoleOf(owner, p);
            c.bot = IsBot(p);
            c.alive = true;
            c.dreaming = DungeonKit::IsDreaming(p);
            c.victim = victim == p;
            c.distYd = p->GetExactDist2d(portal);
            all.push_back(c);
        }
        for (uint64 const raw : PortalBotOrder(all, _spec.rules, PlacesLeft()))
            out.push_back(ObjectGuid(raw));
        return out;
    }

    void DreamPortal::Shut(Creature* owner, char const* why, bool notify)
    {
        if (!IsOpen())
            return;
        uint32 const taken = _taken;
        std::function<void(uint32)> const onClosed = notify ? _spec.onClosed : nullptr;
        LogMechanic(_spec.dungeon, _spec.boss, (std::string(_spec.name) + "-closed").c_str(),
            Acore::StringFormat("why={} taken={} places={} after={}ms", why, taken, _spec.places, _msOpen));
        _jobs.Clear(owner);
        if (_summoned && owner)
            if (GameObject* go = ObjectAccessor::GetGameObject(*owner, _portal))
            {
                // Delete, not DespawnOrUnsummon: that one keeps a goober in the world until its timer ends (an hour).
                go->SetRespawnTime(0);
                go->Delete();
            }
        _jobId = 0;
        _portal.Clear();
        _summoned = false;
        _named = false;
        _msOpen = 0;
        _pending.clear();
        if (onClosed)
            onClosed(taken);
    }

    void DreamPortal::Close(Creature* owner, char const* why)
    {
        Shut(owner, why, true);
    }

    void DreamPortal::Clear(Creature* owner)
    {
        Shut(owner, "clear", false);
        _taken = 0;
    }

    void DreamPortal::Update(Creature* owner, DreamWorld& world, uint32 diff)
    {
        if (!IsOpen() || !owner || !owner->IsInWorld())
            return;
        _msOpen += diff;
        if (!_named && _spec.bots && _spec.anchorEntry && PortalBotsMayTake(_msOpen, Ms(_spec.humansFirst)))
        {
            _named = true;
            _jobs.NameForBots(owner, _jobId);
        }
        _jobs.Update(owner, diff);

        std::vector<ObjectGuid> pending;
        pending.swap(_pending);
        for (ObjectGuid const& guid : pending)
        {
            Player* player = ObjectAccessor::GetPlayer(*owner, guid);
            if (!player)
                continue;
            if (PlacesLeft() == 0)
            {
                LogMechanic(_spec.dungeon, _spec.boss, (std::string(_spec.name) + "-full").c_str(),
                    Acore::StringFormat("player={} taken={}", player->GetName(), _taken));
                continue;
            }
            if (world.Enter(owner, player, _spec.dreamLimit) != DreamEnter::Entered)
                continue;
            ++_taken;
            LogMechanic(_spec.dungeon, _spec.boss, (std::string(_spec.name) + "-place").c_str(),
                Acore::StringFormat("player={} bot={} taken={} places={} t={}ms", player->GetName(),
                    IsBot(player) ? 1 : 0, _taken, _spec.places, _msOpen));
            if (_spec.onEnter)
                _spec.onEnter(player);
        }

        if (!_jobs.IsOpen(_jobId))
            Shut(owner, "lost", true);
        else if (PlacesLeft() == 0)
            Shut(owner, "places", true);
        else if (PortalExpired(_msOpen, Ms(_spec.open)))
            Shut(owner, "time", true);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // In-dream Use jobs
    // ----------------------------------------------------------------------------------------------------------------
    ObjectJobSpec DreamJobSpec(ObjectJobSpec spec, uint32 dreamingAura, uint32 dreamPhase)
    {
        if (dreamingAura && !spec.who.auraSpell)
        {
            spec.who.auraSpell = dreamingAura;
            spec.who.minStacks = std::max<uint8>(1, spec.who.minStacks);
        }
        spec.anchorPhaseMask = dreamPhase;
        std::function<void(BossMechanics::MechanicRef&)> const before = spec.configure;
        spec.configure = [before, dreamPhase](BossMechanics::MechanicRef& ref)
        {
            if (before)
                before(ref);
            ref.PhaseMask(dreamPhase);      // mod-boss-mechanics BM-W1 (F18): drawn and judged in the dream
        };
        return spec;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // ClickJobs
    // ----------------------------------------------------------------------------------------------------------------
    namespace
    {
        uint32 ClickMarker(ClickJobSpec const& spec)
        {
            return spec.doneAura ? spec.doneAura : spec.clickSpell;
        }

        // A player casting the click spell at `target` now.
        bool CastingAt(Player const* p, uint32 clickSpell, ObjectGuid target)
        {
            Spell const* spell = p ? p->GetCurrentSpell(CURRENT_GENERIC_SPELL) : nullptr;
            return spell && spell->GetSpellInfo() && spell->GetSpellInfo()->Id == clickSpell
                && spell->m_targets.GetUnitTargetGUID() == target;
        }

        void SayClick(ClickJobSpec const& spec, char const* what, std::string const& detail = {})
        {
            LogMechanic(spec.dungeon, spec.boss, (std::string(spec.name) + "-" + what).c_str(), detail);
        }
    }

    ClickJobs::Job* ClickJobs::Find(uint32 id)
    {
        auto it = std::find_if(_jobs.begin(), _jobs.end(), [id](Job const& j) { return j.id == id; });
        return it == _jobs.end() ? nullptr : &*it;
    }

    ClickJobs::Job const* ClickJobs::Find(uint32 id) const
    {
        auto it = std::find_if(_jobs.begin(), _jobs.end(), [id](Job const& j) { return j.id == id; });
        return it == _jobs.end() ? nullptr : &*it;
    }

    uint32 ClickJobs::Open(Creature* owner, Creature* target, ClickJobSpec spec)
    {
        if (!owner || !owner->IsInWorld() || !target || !target->IsInWorld() || !target->IsAlive())
            return 0;
        if (uint32 const existing = JobOn(target->GetGUID()))
        {
            SayClick(spec, "open-refused", Acore::StringFormat("target={} job {} already open", target->GetEntry(),
                existing));
            return 0;
        }
        if (!spec.clickSpell || !sSpellMgr->GetSpellInfo(spec.clickSpell))
            SayClick(spec, "no-spell", Acore::StringFormat("target={} spell={}: humans cannot click it",
                target->GetEntry(), spec.clickSpell));
        Job job;
        job.id = _nextId++;
        job.target = target->GetGUID();
        job.spec = std::move(spec);
        job.sinceHumanMs = job.spec.yieldBackMs;
        if (job.spec.setClickFlag)
            target->SetNpcFlag(UNIT_NPC_FLAG_SPELLCLICK);
        SayClick(job.spec, "open", Acore::StringFormat("id={} target={} spell={}", job.id, target->GetEntry(),
            job.spec.clickSpell));
        _jobs.push_back(std::move(job));
        return _jobs.back().id;
    }

    bool ClickJobs::NameForBots(Creature* owner, uint32 id)
    {
        Job* job = Find(id);
        if (!owner || !job || !job->spec.bots)
            return false;
        job->named = true;
        SayClick(job->spec, "named", Acore::StringFormat("id={}", id));
        SyncSoak(owner, *job, false);
        return true;
    }

    void ClickJobs::UnnameForBots(Creature* owner, uint32 id)
    {
        Job* job = Find(id);
        if (!job || !job->named)
            return;
        job->named = false;
        DropSoak(owner, *job);
        SayClick(job->spec, "unnamed", Acore::StringFormat("id={}", id));
    }

    void ClickJobs::DropSoak(Creature* owner, Job& job)
    {
        if (job.soak)
            _soaks.Cancel(owner, job.soak);
        job.soak = 0;
        job.carriers.clear();
    }

    void ClickJobs::SyncSoak(Creature* owner, Job& job, bool humanCasting)
    {
        bool const wanted = JobSoakWanted(true, job.named && job.spec.bots, humanCasting, job.sinceHumanMs,
            job.spec.yieldBackMs);
        if (!wanted)
        {
            if (job.soak)
            {
                DropSoak(owner, job);
                SayClick(job.spec, "yield-to-human", Acore::StringFormat("id={}", job.id));
            }
            return;
        }
        GuidSet carriers;
        if (job.spec.botCarriers)
        {
            for (ObjectGuid const& g : job.spec.botCarriers(owner))
                carriers.insert(g);
        }
        else
            for (auto const& ref : owner->GetMap()->GetPlayers())
                if (Player* p = ref.GetSource(); Counts(p) && IsBot(p))
                    carriers.insert(p->GetGUID());
        if (carriers.empty())
        {
            DropSoak(owner, job);
            return;
        }
        if (job.soak)
        {
            std::vector<uint32> const live = _soaks.Ids();
            bool const alive = std::find(live.begin(), live.end(), job.soak) != live.end();
            if (alive && carriers == job.carriers)
                return;
            DropSoak(owner, job);
        }
        Creature* target = ObjectAccessor::GetCreature(*owner, job.target);
        if (!target)
            return;
        DwellSoakSpec soak;
        soak.radius = job.spec.radius;
        soak.dwell = job.spec.dwell;
        soak.count = 1;
        soak.who = job.spec.who;
        soak.who.carriers = carriers;
        soak.excludeAura = job.spec.excludeAura;
        soak.draw = job.spec.draw;
        soak.color = job.spec.color;
        soak.tag = job.spec.tag;
        if (uint32 const mask = job.spec.phaseMask)
            soak.configure = [mask](BossMechanics::MechanicRef& ref) { ref.PhaseMask(mask); };     // BM-W1 (F18)
        if (job.spec.configureSoak)
            soak.configure = [phase = std::move(soak.configure), more = job.spec.configureSoak](
                BossMechanics::MechanicRef& ref)
            {
                if (phase)
                    phase(ref);
                more(ref);
            };
        soak.dungeon = job.spec.dungeon;
        soak.boss = job.spec.boss;
        soak.name = job.spec.name;
        uint32 const jobId = job.id;
        soak.onDone = [this, jobId](Player* taker, Unit* /*anchor*/)
        {
            if (taker)
                _botDone.emplace_back(jobId, taker->GetGUID());
        };
        job.soak = _soaks.Add(owner, target, std::move(soak));
        job.carriers = job.soak ? carriers : GuidSet();
        if (!job.soak)
            SayClick(job.spec, "soak-refused", Acore::StringFormat("id={}", job.id));
    }

    void ClickJobs::Shut(Creature* owner, Job& job, Creature* target)
    {
        uint32 const marker = ClickMarker(job.spec);
        if (owner && owner->IsInWorld())
            for (auto const& ref : owner->GetMap()->GetPlayers())
                if (Player* p = ref.GetSource(); p && CastingAt(p, job.spec.clickSpell, job.target))
                    p->InterruptSpell(CURRENT_GENERIC_SPELL, false);
        if (target)
        {
            if (marker)
                target->RemoveAurasDueToSpell(marker);
            if (job.spec.setClickFlag)
                target->RemoveNpcFlag(UNIT_NPC_FLAG_SPELLCLICK);
        }
        DropSoak(owner, job);
    }

    void ClickJobs::Finish(Creature* owner, uint32 id, Player* taker, char const* how)
    {
        Job* job = Find(id);
        if (!job)
            return;
        Creature* target = ObjectAccessor::GetCreature(*owner, job->target);
        ClickJobSpec const spec = job->spec;
        SayClick(spec, "done", Acore::StringFormat("id={} target={} by={} how={}", id, target ? target->GetEntry() : 0,
            taker ? taker->GetName() : "?", how));
        if (spec.closeOnDone)
        {
            Shut(owner, *job, target);
            _jobs.erase(std::find_if(_jobs.begin(), _jobs.end(), [id](Job const& j) { return j.id == id; }));
        }
        else
        {
            DropSoak(owner, *job);
            if (target && taker)
                if (uint32 const marker = ClickMarker(spec))
                    target->RemoveAurasDueToSpell(marker, taker->GetGUID());
        }
        if (spec.onDone && taker && target)
            spec.onDone(taker, target);
    }

    void ClickJobs::Close(Creature* owner, uint32 id)
    {
        Job* job = Find(id);
        if (!job || !owner)
            return;
        Shut(owner, *job, ObjectAccessor::GetCreature(*owner, job->target));
        SayClick(job->spec, "closed", Acore::StringFormat("id={}", id));
        _jobs.erase(std::find_if(_jobs.begin(), _jobs.end(), [id](Job const& j) { return j.id == id; }));
    }

    void ClickJobs::Clear(Creature* owner)
    {
        for (uint32 const id : Ids())
            Close(owner, id);
        _soaks.Clear(owner);
        _botDone.clear();
        _pollMs = 0;
    }

    void ClickJobs::Update(Creature* owner, uint32 diff)
    {
        if (!owner || !owner->IsInWorld() || _jobs.empty())
            return;
        _soaks.Update(owner, diff);
        std::vector<std::pair<uint32, ObjectGuid>> botDone;
        botDone.swap(_botDone);
        _pollMs += diff;
        bool const poll = _pollMs >= kPollMs;
        uint32 const elapsed = _pollMs;
        if (poll)
            _pollMs = 0;

        for (uint32 const id : Ids())
        {
            Job* job = Find(id);
            if (!job)
                continue;
            Creature* target = ObjectAccessor::GetCreature(*owner, job->target);
            if (!target || !target->IsInWorld() || !target->IsAlive())
            {
                SayClick(job->spec, "lost", Acore::StringFormat("id={}", id));
                Close(owner, id);
                continue;
            }
            Player* humanTaker = nullptr;
            bool humanCasting = false;
            if (poll)
            {
                // The markers on the creature, each with its caster: the first in range takes it; one out of range
                // (a knockback after the cast) is dropped.
                if (uint32 const marker = ClickMarker(job->spec))
                {
                    std::vector<ObjectGuid> drop;
                    auto const range = target->GetAppliedAuras().equal_range(marker);
                    for (auto it = range.first; it != range.second; ++it)
                    {
                        ObjectGuid const caster = it->second->GetBase()->GetCasterGUID();
                        Player* p = ObjectAccessor::GetPlayer(*owner, caster);
                        bool const valid = Counts(p) && p->GetMap() == owner->GetMap()
                            && p->GetExactDist2d(target) <= job->spec.useRangeYd;
                        if (!valid)
                            drop.push_back(caster);
                        else if (!humanTaker)
                            humanTaker = p;     // a second valid one keeps its marker for the next poll
                    }
                    for (ObjectGuid const& caster : drop)
                        target->RemoveAurasDueToSpell(marker, caster);
                }
                for (auto const& ref : owner->GetMap()->GetPlayers())
                    if (Player* p = ref.GetSource(); Counts(p) && CastingAt(p, job->spec.clickSpell, job->target))
                        humanCasting = true;
                job->sinceHumanMs = humanCasting ? 0 : std::min<uint32>(job->sinceHumanMs + elapsed, 600000);
            }

            Player* botTaker = nullptr;
            for (auto const& [jobId, guid] : botDone)
                if (jobId == id && !botTaker)
                    botTaker = ObjectAccessor::GetPlayer(*owner, guid);
            if (botTaker)
            {
                job->soak = 0;      // the held Soak ended with this completion
                job->carriers.clear();
            }

            switch (PickJobTaker(humanTaker != nullptr, botTaker != nullptr))
            {
                case JobTaker::Human:
                    Finish(owner, id, humanTaker, "click");
                    continue;
                case JobTaker::Bot:
                    Finish(owner, id, botTaker, "dwell");
                    continue;
                default:
                    break;
            }
            if (poll)
                SyncSoak(owner, *job, humanCasting);
        }
    }

    bool ClickJobs::IsOpen(uint32 id) const
    {
        return Find(id) != nullptr;
    }

    uint32 ClickJobs::JobOn(ObjectGuid target) const
    {
        for (Job const& j : _jobs)
            if (j.target == target)
                return j.id;
        return 0;
    }

    std::vector<uint32> ClickJobs::Ids() const
    {
        std::vector<uint32> out;
        out.reserve(_jobs.size());
        for (Job const& j : _jobs)
            out.push_back(j.id);
        return out;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // DreamCrossing
    // ----------------------------------------------------------------------------------------------------------------
    bool DreamCrossing::Open(Creature* owner, DreamWorld const& world, GameObject* portal, GameObject* light,
        CrossingSpec spec)
    {
        if (!owner || !owner->IsInWorld() || !portal || !light || IsOpen() || !world.Armed())
        {
            LogMechanic(spec.dungeon, spec.boss, "crossing-refused", Acore::StringFormat("open={} portal={} light={} "
                "armed={}", IsOpen() ? 1 : 0, portal ? 1 : 0, light ? 1 : 0, world.Armed() ? 1 : 0));
            return false;
        }
        _spec = std::move(spec);
        _clockMs = 0;
        _planMs = 0;
        _lastCross.clear();
        _plan.clear();
        _pending.clear();

        auto door = [this](uint32 useSpell, bool intoDream, char const* name)
        {
            ObjectJobSpec job;
            job.useSpell = useSpell;
            job.useRangeYd = _spec.useRangeYd;
            job.anchorEntry = _spec.anchorEntry;
            job.radius = _spec.radius;
            job.dwell = _spec.dwell;
            job.draw = _spec.draw;
            job.color = _spec.color;
            job.tag = _spec.tag;
            job.closeOnDone = false;        // the open door (heroic): never closes, no place limit
            job.lockOnClose = true;
            job.botCarriers = [this, intoDream](Creature* o)
            {
                std::vector<ObjectGuid> out;
                for (ObjectGuid const& g : _plan)
                    if (Player* p = ObjectAccessor::GetPlayer(*o, g); p && DungeonKit::IsDreaming(p) != intoDream)
                        out.push_back(g);
                return out;
            };
            job.onDone = [this, intoDream](Player* taker, GameObject* /*object*/)
            {
                if (taker)
                    _pending.emplace_back(taker->GetGUID(), intoDream);
            };
            job.dungeon = _spec.dungeon;
            job.boss = _spec.boss;
            job.name = name;
            return job;
        };
        _portalJob = _jobs.Open(owner, portal, door(_spec.portalUseSpell, true, "door-dream"));
        _lightJob = _portalJob ? _jobs.Open(owner, light, DreamJobSpec(door(_spec.lightUseSpell, false, "door-wake"),
            world.Spec().aura, world.Spec().phaseMask)) : 0;
        if (!_portalJob || !_lightJob)
        {
            _jobs.Clear(owner);
            _portalJob = 0;
            _lightJob = 0;
            return false;
        }
        if (_spec.anchorEntry)
        {
            _jobs.NameForBots(owner, _portalJob);
            _jobs.NameForBots(owner, _lightJob);
        }
        LogMechanic(_spec.dungeon, _spec.boss, "crossing-opened", Acore::StringFormat("dps={} at={} healer={}ms "
            "bots={}", _spec.rules.dpsInDream, _spec.rules.crossAtStacks, _spec.rules.healerPeriodMs,
            _spec.anchorEntry ? 1 : 0));
        return true;
    }

    uint32 DreamCrossing::MsSinceCross(ObjectGuid player) const
    {
        auto it = _lastCross.find(player);
        uint32 const since = it == _lastCross.end() ? 0 : it->second;
        return _clockMs > since ? _clockMs - since : 0;
    }

    void DreamCrossing::Plan(Creature* owner)
    {
        std::vector<Crosser> all;
        for (auto const& ref : owner->GetMap()->GetPlayers())
        {
            Player* p = ref.GetSource();
            if (!p || !p->IsInWorld() || p->IsGameMaster())
                continue;
            Crosser c;
            c.guid = p->GetGUID().GetRawValue();
            c.role = RoleOf(owner, p);
            c.bot = IsBot(p);
            c.alive = p->IsAlive();
            c.dreaming = DungeonKit::IsDreaming(p);
            c.stacks = _spec.stacksOf ? _spec.stacksOf(p) : 0;
            c.msSinceCross = MsSinceCross(p->GetGUID());
            all.push_back(c);
        }
        std::vector<ObjectGuid> plan;
        for (uint64 const raw : PlanCrossings(all, _spec.rules))
            plan.push_back(ObjectGuid(raw));
        if (plan != _plan && !plan.empty())
            LogMechanic(_spec.dungeon, _spec.boss, "crossing-plan", Acore::StringFormat("bots={} t={}ms", plan.size(),
                _clockMs));
        _plan = std::move(plan);
    }

    void DreamCrossing::Crossed(Creature* owner, DreamWorld& world, Player* player, bool intoDream)
    {
        bool const ok = intoDream
            ? world.Enter(owner, player, Milliseconds(0)) == DreamEnter::Entered
            : world.Wake(owner, player, DreamWake::Door);
        if (!ok)
            return;
        _lastCross[player->GetGUID()] = _clockMs;
        LogMechanic(_spec.dungeon, _spec.boss, "crossing", Acore::StringFormat("player={} bot={} into={} t={}ms",
            player->GetName(), IsBot(player) ? 1 : 0, intoDream ? "dream" : "awake", _clockMs));
        if (_spec.onCross)
            _spec.onCross(player, intoDream);
    }

    void DreamCrossing::Update(Creature* owner, DreamWorld& world, uint32 diff)
    {
        if (!IsOpen() || !owner || !owner->IsInWorld())
            return;
        _clockMs += diff;
        _planMs += diff;
        if (_planMs >= ObjectJobs::kPollMs)
        {
            _planMs = 0;
            Plan(owner);
        }
        _jobs.Update(owner, diff);
        std::vector<std::pair<ObjectGuid, bool>> pending;
        pending.swap(_pending);
        for (auto const& [guid, intoDream] : pending)
            if (Player* player = ObjectAccessor::GetPlayer(*owner, guid))
                Crossed(owner, world, player, intoDream);
    }

    void DreamCrossing::Clear(Creature* owner)
    {
        if (IsOpen())
            LogMechanic(_spec.dungeon, _spec.boss, "crossing-closed", Acore::StringFormat("t={}ms", _clockMs));
        _jobs.Clear(owner);
        _portalJob = 0;
        _lightJob = 0;
        _plan.clear();
        _pending.clear();
        _lastCross.clear();
    }

    // ----------------------------------------------------------------------------------------------------------------
    // CarriedUnit
    // ----------------------------------------------------------------------------------------------------------------
    void CarriedUnit::Arm(CarriedUnitSpec spec)
    {
        _spec = std::move(spec);
    }

    Creature* CarriedUnit::Spawn(Creature* owner, Position const& at)
    {
        if (!owner || !owner->IsInWorld() || !_spec.entry || IsUp())
            return nullptr;
        uint32 const carried = _spec.carried ? _spec.carried() : 0;
        if (!carried)
        {
            LogMechanic(_spec.dungeon, _spec.boss, (std::string(_spec.name) + "-none").c_str(), "carried=0");
            return nullptr;
        }
        TempSummon* unit = owner->SummonCreature(_spec.entry, at, TEMPSUMMON_MANUAL_DESPAWN);
        if (!unit)
        {
            LogMechanic(_spec.dungeon, _spec.boss, (std::string(_spec.name) + "-summon-failed").c_str(),
                Acore::StringFormat("entry={}", _spec.entry));
            return nullptr;
        }
        unit->SetPhaseMask(_spec.phaseMask, true);
        unit->SetRegeneratingHealth(false);
        unit->SetReactState(REACT_PASSIVE);
        _health = std::max<uint32>(1, CarriedSpawnHealth(carried, unit->GetMaxHealth()));
        unit->SetHealth(_health);
        _guid = unit->GetGUID();
        _pollMs = 0;
        LogMechanic(_spec.dungeon, _spec.boss, (std::string(_spec.name) + "-spawn").c_str(),
            Acore::StringFormat("health={}/{} phase={} at=({:.1f}, {:.1f}, {:.1f})", _health, unit->GetMaxHealth(),
                _spec.phaseMask, at.GetPositionX(), at.GetPositionY(), at.GetPositionZ()));
        return unit;
    }

    void CarriedUnit::End(Creature* owner, CarriedEnd end, bool despawn)
    {
        if (!IsUp())
            return;
        Creature* unit = owner ? ObjectAccessor::GetCreature(*owner, _guid) : nullptr;
        if (end != CarriedEnd::Killed && unit && unit->IsAlive())
            _health = CarriedClamp(unit->GetHealth(), _health);
        uint32 const health = end == CarriedEnd::Killed ? 0 : _health;
        LogMechanic(_spec.dungeon, _spec.boss, (std::string(_spec.name) + "-" + kCarriedEndNames[uint8(end)]).c_str(),
            Acore::StringFormat("health={}", health));
        if (despawn && unit)
            unit->DespawnOrUnsummon();
        _guid.Clear();
        _health = health;
        if (_spec.report)
            _spec.report(health, end);
    }

    void CarriedUnit::Update(Creature* owner, uint32 diff)
    {
        if (!IsUp() || !owner || !owner->IsInWorld())
            return;
        _pollMs += diff;
        if (_pollMs < kPollMs)
            return;
        _pollMs = 0;
        Creature* unit = ObjectAccessor::GetCreature(*owner, _guid);
        if (!unit)
        {
            End(owner, CarriedEnd::Stood, false);       // despawned by someone else: its last health stands
            return;
        }
        if (!unit->IsAlive())
        {
            End(owner, CarriedEnd::Killed, false);
            return;
        }
        uint32 const now = unit->GetHealth();
        if (now > _health)
            unit->SetHealth(_health);                   // no regeneration, no evade refill
        else
            _health = now;
    }

    void CarriedUnit::Report(Creature* owner)
    {
        if (!IsUp() || !owner)
            return;
        Creature* unit = ObjectAccessor::GetCreature(*owner, _guid);
        if (!unit || !unit->IsAlive())
        {
            Update(owner, kPollMs);                     // gone or dead: the poll's path reports it
            return;
        }
        _health = CarriedClamp(unit->GetHealth(), _health);
        LogMechanic(_spec.dungeon, _spec.boss, (std::string(_spec.name) + "-report").c_str(),
            Acore::StringFormat("health={}", _health));
        if (_spec.report)
            _spec.report(_health, CarriedEnd::Report);
    }

    void CarriedUnit::Lose(Creature* owner)
    {
        End(owner, CarriedEnd::Lost, true);
    }

    void CarriedUnit::Stand(Creature* owner)
    {
        End(owner, CarriedEnd::Stood, true);
    }

    bool CarriedUnit::OnSummonDied(Creature* owner, Creature* summon)
    {
        if (!summon || !IsUp() || summon->GetGUID() != _guid)
            return false;
        End(owner, CarriedEnd::Killed, false);
        return true;
    }

    void CarriedUnit::Describe(BossMechanics::Descriptor& d) const
    {
        if (!_spec.entry)
            return;
        for (BossMechanics::IgnoreEntry const& e : d.ignores)
            if (e.entry == _spec.entry)
                return;
        d.ignores.emplace_back(_spec.entry);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // DreamFight
    // ----------------------------------------------------------------------------------------------------------------
    void DreamFight::Arm(Creature* owner, DreamFightSpec spec)
    {
        _spec = std::move(spec);
        _carriedWholeFight = false;
        DreamSpec dream = _spec.dream;
        std::function<void(Player*, ObjectGuid, DreamWake)> const wake = dream.onWake;
        // Rule 79: the carried unit reports at every wake (the instance keeps the lower health).
        dream.onWake = [this, owner, wake](Player* player, ObjectGuid guid, DreamWake why)
        {
            _carried.Report(owner);
            if (wake)
                wake(player, guid, why);
        };
        _world.Arm(owner, std::move(dream));
        _carried.Arm(_spec.carried);
    }

    Creature* DreamFight::SpawnCarried(Creature* owner, Position const& arrival, bool wholeFight)
    {
        if (!owner || !_spec.carried.entry || _carried.IsUp() || !_spec.carriedDue || !_spec.carriedDue())
            return nullptr;
        Position const at = _spec.carriedSpot ? _spec.carriedSpot(arrival) : arrival;
        Creature* unit = _carried.Spawn(owner, at);
        if (unit)
            _carriedWholeFight = wholeFight;
        return unit;
    }

    GameObject* DreamFight::OpenPortal(Creature* owner, Position const& at, std::optional<uint32> places,
        std::optional<Milliseconds> open, std::optional<Milliseconds> dreamLimit)
    {
        if (!owner || !_world.Armed() || _portal.IsOpen())
            return nullptr;
        DreamPortalSpec spec = _spec.portal;
        if (places)
            spec.places = *places;
        if (open)
            spec.open = *open;
        if (dreamLimit)
            spec.dreamLimit = *dreamLimit;
        GameObject* go = _portal.OpenAt(owner, _spec.portalEntry, at, std::move(spec));
        if (go)
            SpawnCarried(owner, at, false);
        return go;
    }

    void DreamFight::Update(Creature* owner, uint32 diff)
    {
        if (!owner || !owner->IsInWorld() || !_world.Armed())
            return;
        _world.Update(owner, diff);
        _portal.Update(owner, _world, diff);
        _carried.Update(owner, diff);
        // The dream is over (the portal shut, nobody dreaming): its carried unit reports and its body goes until the
        // next portal (the FangLordDream contract).
        if (_carried.IsUp() && !_carriedWholeFight && !_portal.IsOpen() && _world.Count() == 0
            && _world.LivingDreamers(owner) == 0)
            _carried.Stand(owner);
    }

    void DreamFight::Close(Creature* owner, DreamWake why, bool lost)
    {
        _portal.Clear(owner);
        if (lost)
            _carried.Lose(owner);
        else
            _carried.Stand(owner);
        _carriedWholeFight = false;
        _world.ReleaseAll(owner, why);
    }

    void DreamFight::Evaded(Creature* owner)
    {
        Close(owner, DreamWake::Evade, false);
    }

    void DreamFight::Reset(Creature* owner)
    {
        Close(owner, DreamWake::Reset, false);
    }

    void DreamFight::OwnerDied(Creature* owner)
    {
        Close(owner, DreamWake::OwnerDied, true);
    }

    void DreamFight::FightEnd(Creature* owner, DreamWake why)
    {
        Close(owner, why, false);
    }
}
