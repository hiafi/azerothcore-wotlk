/*
 * mod-dungeon-bosses, Molten Core: linked portals (PortalPairs.h).
 */

#include "PortalPairs.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "MoltenCoreKit.h"
#include "MoltenCoreRework.h"
#include "ObjectAccessor.h"
#include "PassiveAI.h"
#include "Player.h"
#include "SharedDefines.h"
#include "SpellDefines.h"
#include "TemporarySummon.h"
#include <algorithm>

namespace
{
    using namespace MoltenCoreRework;

    // Keeps the clicks for its PortalPairs, which reads them in the owner's update.
    struct npc_mcore_portal : public NullCreatureAI
    {
        explicit npc_mcore_portal(Creature* creature) : NullCreatureAI(creature) { }

        void OnSpellClick(Unit* clicker, bool& /*result*/) override
        {
            if (Player const* player = clicker ? clicker->ToPlayer() : nullptr)
                if (std::find(clicks.begin(), clicks.end(), player->GetGUID()) == clicks.end())
                    clicks.push_back(player->GetGUID());
        }

        std::vector<ObjectGuid> clicks;
    };
}

namespace MoltenCoreKit
{
    uint32 PortalPairs::Open(Creature* owner, Position const& at)
    {
        if (!owner || !_spec.entry)
            return kNoPortal;

        Creature* body = owner->SummonCreature(_spec.entry, at, TEMPSUMMON_MANUAL_DESPAWN);
        if (!body)
            return kNoPortal;

        body->SetReactState(REACT_PASSIVE);
        body->RemoveNpcFlag(UNIT_NPC_FLAG_SPELLCLICK);
        _ends.push_back({ body->GetGUID(), at });
        return _links.Add();
    }

    bool PortalPairs::Link(Creature* owner, uint32 a, uint32 b, uint32 displayId)
    {
        if (a == b || !Body(owner, a) || !Body(owner, b))
            return false;

        for (uint32 const end : { a, b })
            if (uint32 const old = _links.Partner(end); old != kNoPortal)
                SetClickable(owner, old, false);

        if (!_links.Link(a, b))
            return false;

        for (uint32 const end : { a, b })
        {
            Body(owner, end)->SetDisplayId(displayId, _spec.scale);
            SetClickable(owner, end, true);
        }
        return true;
    }

    uint32 PortalPairs::OpenPair(Creature* owner, Position const& a, Position const& b, uint32 displayId)
    {
        uint32 const first = Open(owner, a);
        uint32 const second = first == kNoPortal ? kNoPortal : Open(owner, b);
        if (second != kNoPortal && Link(owner, first, second, displayId))
            return first;

        for (uint32 const end : { first, second })
            if (Creature* body = Body(owner, end))
                body->DespawnOrUnsummon();

        return kNoPortal;
    }

    void PortalPairs::ClosePair(Creature* owner, uint32 end)
    {
        uint32 const other = _links.Partner(end);
        std::erase_if(_held, [this, owner, end, other](Traveler const& t)
        {
            if (t.from != end && (other == kNoPortal || t.from != other))
                return false;

            Free(owner, t.guid);
            return true;
        });
        _links.Unlink(end);
        for (uint32 const gone : { end, other })
            if (Creature* body = Body(owner, gone))
                body->DespawnOrUnsummon();
    }

    bool PortalPairs::Enter(Creature* owner, Player* player, uint32 end)
    {
        uint32 const to = _links.Partner(end);
        if (!owner || to == kNoPortal || !CountsAsPlayer(player) || player->GetMap() != owner->GetMap()
            || player->IsBeingTeleported() || player->GetVehicle() || Inside(player->GetGUID()))
            return false;

        ObjectGuid const guid = player->GetGUID();
        PortalVerdict const verdict = _spec.onEnter ? _spec.onEnter(player, end, to) : PortalVerdict();
        player->InterruptNonMeleeSpells(false);
        if (_spec.gateLook)
            player->CastSpell(player, _spec.gateLook, true);

        if (!verdict.holdMs || !_spec.parkSpell)
        {
            ComeOut(owner, { guid }, to);
            return true;
        }

        Traveler t;
        t.guid = guid;
        t.from = end;
        t.to = to;
        t.leftMs = verdict.holdMs;
        t.exposedMs = verdict.exposed ? kExposedMs : 0;
        _held.push_back(t);
        player->CastSpell(player, _spec.parkSpell, true);
        if (_spec.shelterSpell && !verdict.exposed)
            player->CastSpell(player, _spec.shelterSpell, true);

        return true;
    }

    void PortalPairs::Release(Creature* owner)
    {
        std::vector<Traveler> out;
        std::erase_if(_held, [&out](Traveler const& t)
        {
            if (t.leftMs != kHeldInTransit)
                return false;

            out.push_back(t);
            return true;
        });
        Leave(owner, out);
    }

    void PortalPairs::Expose(Creature* owner, GuidSet const& players)
    {
        for (Traveler& t : _held)
        {
            if (!players.contains(t.guid))
                continue;

            t.exposedMs = kExposedMs;
            if (Player* player = ObjectAccessor::GetPlayer(*owner, t.guid))
                player->RemoveAurasDueToSpell(_spec.shelterSpell);
        }
    }

    void PortalPairs::Update(Creature* owner, uint32 diff)
    {
        for (auto& [guid, leftMs] : _justOut)
            leftMs -= std::min(leftMs, diff);
        std::erase_if(_justOut, [](std::pair<ObjectGuid, uint32> const& p) { return !p.second; });

        std::vector<Traveler> out;
        std::erase_if(_held, [this, owner, diff, &out](Traveler& t)
        {
            // The dead keep neither aura; whoever left the map lost both on the way.
            Player* player = ObjectAccessor::GetPlayer(*owner, t.guid);
            if (!CountsAsPlayer(player))
            {
                Free(owner, t.guid);
                return true;
            }

            if (t.exposedMs)
            {
                t.exposedMs -= std::min(t.exposedMs, diff);
                if (!t.exposedMs && _spec.shelterSpell)
                    player->CastSpell(player, _spec.shelterSpell, true);
            }
            if (t.leftMs == kHeldInTransit)
                return false;

            t.leftMs -= std::min(t.leftMs, diff);
            if (t.leftMs)
                return false;

            out.push_back(t);
            return true;
        });
        Leave(owner, out);

        for (uint32 end = 0; end < _ends.size(); ++end)
        {
            Creature* body = Body(owner, end);
            npc_mcore_portal* ai = body ? dynamic_cast<npc_mcore_portal*>(body->AI()) : nullptr;
            if (!ai || ai->clicks.empty())
                continue;

            std::vector<ObjectGuid> clicks;
            clicks.swap(ai->clicks);
            for (ObjectGuid const& guid : clicks)
            {
                Player* player = ObjectAccessor::GetPlayer(*owner, guid);
                bool const justOut = std::any_of(_justOut.begin(), _justOut.end(),
                    [&guid](std::pair<ObjectGuid, uint32> const& p) { return p.first == guid; });
                if (!player || justOut || IsBotPlayer(player)
                    || player->GetExactDist2d(&_ends[end].at) > _spec.useYd)
                    continue;

                Enter(owner, player, end);
            }
        }
    }

    void PortalPairs::Clear(Creature* owner)
    {
        for (Traveler const& t : _held)
            Free(owner, t.guid);

        _held.clear();
        _justOut.clear();
        for (uint32 end = 0; end < _ends.size(); ++end)
            if (Creature* body = Body(owner, end))
                body->DespawnOrUnsummon();

        _ends.clear();
        _links.Clear();
    }

    bool PortalPairs::Inside(ObjectGuid player) const
    {
        return std::any_of(_held.begin(), _held.end(), [&player](Traveler const& t) { return t.guid == player; });
    }

    GuidSet PortalPairs::Held() const
    {
        GuidSet out;
        for (Traveler const& t : _held)
            out.insert(t.guid);

        return out;
    }

    GuidSet PortalPairs::HeldIn(uint32 end) const
    {
        GuidSet out;
        for (Traveler const& t : _held)
            if (t.from == end || t.to == end)
                out.insert(t.guid);

        return out;
    }

    Position PortalPairs::At(uint32 end) const
    {
        return end < _ends.size() ? _ends[end].at : Position();
    }

    Creature* PortalPairs::Body(Creature const* owner, uint32 end) const
    {
        return owner && end < _ends.size() ? ObjectAccessor::GetCreature(*owner, _ends[end].body) : nullptr;
    }

    void PortalPairs::SetClickable(Creature const* owner, uint32 end, bool on) const
    {
        Creature* body = Body(owner, end);
        if (!body)
            return;

        if (on)
            body->SetNpcFlag(UNIT_NPC_FLAG_SPELLCLICK);
        else
            body->RemoveNpcFlag(UNIT_NPC_FLAG_SPELLCLICK);
    }

    void PortalPairs::Free(Creature const* owner, ObjectGuid guid) const
    {
        Player* player = owner ? ObjectAccessor::GetPlayer(*owner, guid) : nullptr;
        if (!player)
            return;

        for (uint32 const spell : { _spec.parkSpell, _spec.shelterSpell })
            if (spell)
                player->RemoveAurasDueToSpell(spell);
    }

    void PortalPairs::ComeOut(Creature* owner, std::vector<ObjectGuid> const& players, uint32 to)
    {
        Position const at = At(to);
        std::vector<ObjectGuid> out;
        for (ObjectGuid const& guid : players)
        {
            Free(owner, guid);
            Player* player = ObjectAccessor::GetPlayer(*owner, guid);
            if (!CountsAsPlayer(player))
                continue;

            Vec2 const spot = ExitSpot({ at.GetPositionX(), at.GetPositionY() }, uint32(out.size()), _spec.exitYd);
            float z = at.GetPositionZ();
            owner->UpdateGroundPositionZ(spot.x, spot.y, z);
            player->NearTeleportTo(spot.x, spot.y, z, player->GetOrientation());
            if (_spec.gateLook)
                player->CastSpell(player, _spec.gateLook, true);

            _justOut.emplace_back(guid, _spec.againMs);
            out.push_back(guid);
        }
        if (!out.empty() && _spec.onExit)
            _spec.onExit(out, to);
    }

    void PortalPairs::Leave(Creature* owner, std::vector<Traveler> const& out)
    {
        for (uint32 end = 0; end < _ends.size(); ++end)
        {
            std::vector<ObjectGuid> wave;
            for (Traveler const& t : out)
                if (t.to == end)
                    wave.push_back(t.guid);

            if (!wave.empty())
                ComeOut(owner, wave, end);
        }
    }
}

void AddSC_mcore_portal_pairs()
{
    RegisterDungeonReworkCreatureAI(npc_mcore_portal, kInstanceScriptName);
}
