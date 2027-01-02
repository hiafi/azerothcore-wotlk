/*
 * mod-dungeon-bosses, Razorfen Downs D1: The Idol (slot 4, encounter 1179), "the oven's defense": Belnistrasz 8516
 * channels at the channel point while four waves of Death's Head come in by the room's exits, the idol itself burns the
 * room, and Plaguemaw the Rotting 7356 (the Gourmand) closes it. Build spec docs/dungeons/razorfen-downs-rework.md "The
 * Idol" (S:94-300, Build spec 264-300); handoff section 3.5 D1 digest and rules 112, 115, 123, 124, sections 3.6, 3.8,
 * 3.9 rows 1-3, section 7 #18, #20, #21, #22, #37 and section 10. WP-S0's shell (the script names, the arena guard,
 * NoAssist, the pull and death lines, the slot's DONE at Plaguemaw's death, `.dbtest rfd idol info`) is kept; bound by
 * apps/dbc-tools source/npcs/razorfen_downs/the_idol.py. Pure rules and numbers: IdolLogic.h (its header lists ID1 to
 * ID7).
 *
 *   slot      SLOT_IDOL (4), the controller's: IN_PROGRESS at "Begin the ritual" (gossip menu 5300066, action 1001),
 *             DONE at Plaguemaw's death (the instance then puts the fires out and summons the brazier), NOT_STARTED
 *             by its own wipe end (rule 112: no living player in IdolArena or its NW / SW doorways for 3 s,
 *             IdolWipeArena; the same player room for the heat, every pick and the wave targeting, RF-1 Q1 B; the
 *             start's hostile count keeps the unpadded IdolHostileArena)
 *   units     npc_belnistrasz_rework (the controller: gossip, the clock, the waves, the idol's attacks, the wipe, quest
 *             3525's credit for every player in the map holding it, rule 123); npc_rfd_idol_mouth_rework (301975, the
 *             idol's mouth: hostile, passive, unselectable, the registry owner and the only described encounter, the
 *             summoner of every wave unit and of Plaguemaw); 301974 the oven (a look); npc_rfd_idol_wave_rework (the
 *             Patron 301970, Flamecaller 301971, Captain 301972 and the Chef 301973); boss_plaguemaw_rework
 *   numbers   Idol::Health and Idol::Tune; Plaguemaw RazorfenDownsRework::Health::kPlaguemaw (the script sets it)
 *   spells    kSpellsIdol 221600-221627 (28 used); tags 1060-1077 (G1's 1060-1076, 1077 live only)
 *
 * Why the mouth owns the registry (rule 112 reads "Belnistrasz is the registry owner"): a registry hit is cast by a
 * marker that copies its owner's faction (BM MechanicResolve.cpp), so a friendly owner hits no player; Belnistrasz
 * stays the controller (never in combat, never damaged, never a pick) and the hostile mouth trigger owns the encounter,
 * the descriptor and every shape (the Uldaman trial controller's precedent). Bots read the nearest described
 * encounter, so Plaguemaw describes none: he and every wave unit are tracked units of the mouth's encounter.
 *
 * Boss data: kill order Captain 9, Flamecaller 8, Patron 7, the Chef 6, Plaguemaw 5 (all Who::Dps, rule 115); kicks
 * Flame Strike 1, heroic Bloodlust 3 and Stoke the Oven 2; cure Putrid Stench (Disease); purge Bloodlust (heroic);
 * heroic: the walking Patrons (Hungry) are slow, root and stun targets. Every firing logs one INFO line
 * "razorfen-downs-build idol <mechanic> ..."; `.dbtest rfd idol info|state|start|wave|spit|breath|plaguemaw|reset`
 * fires one on demand.
 * Mirrored stock code (AGENTS.md credit rule): the quest credit at the ritual's end (every map player holding 3525)
 * follows the stock npc_belnistrasz (src/server/scripts/Kalimdor/RazorfenDowns/razorfen_downs.cpp); rewritten here.
 */

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "CellImpl.h"
#include "Chat.h"
#include "Creature.h"
#include "CreatureAI.h"
#include "DungeonKit.h"
#include "DungeonKitBarLatch.h"
#include "DungeonKitFields.h"
#include "DungeonKitLanes.h"
#include "GossipDef.h"
#include "GridNotifiers.h"
#include "GridNotifiersImpl.h"
#include "IdolLogic.h"
#include "InstanceScript.h"
#include "Map.h"
#include "MechanicDescriptor.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "ObjectMgr.h"
#include "Pet.h"
#include "Player.h"
#include "QuestDef.h"
#include "RazorfenDownsKit.h"
#include "RazorfenDownsRework.h"
#include "RazorfenDownsShared.h"
#include "RazorfenDownsTestCommand.h"
#include "ScriptedCreature.h"
#include "ScriptedGossip.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include <cmath>
#include <limits>
#include <list>
#include <optional>
#include <string>
#include <utility>
#include <vector>

using namespace Acore::ChatCommands;
using namespace RazorfenDownsRework;
using namespace Idol;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;
using DungeonKit::IsHeroicMap;
using Idol::kKey;

namespace
{
    constexpr uint64 kNever = std::numeric_limits<uint64>::max();
    char constexpr kWaveLogKey[] = "idol-wave";
    char constexpr kPlaguemawLogKey[] = "plaguemaw";
    float constexpr kHostileSearchYd = 45.f;    // from the channel point: the whole room box (corners 34-39 yd)

    // Rule 86: every bar uses the kit's latch. Flame Strike, Stoke and Bloodlust are the kicks; the Chef's and
    // Plaguemaw's bars must land (rule 124: no must-land bar shares a school with the same unit's kickable bars).
    constexpr DungeonKit::BarSpec kStrikeBar{ .spell = SPELL_FLAME_STRIKE_BAR, .tag = BAR_FLAME_STRIKE,
        .name = "flame-strike", .kickable = true, .retryMs = 1000 };
    constexpr DungeonKit::BarSpec kStokeBar{ .spell = SPELL_STOKE_BAR, .tag = BAR_STOKE, .name = "stoke-the-oven",
        .kickable = true, .retryMs = 1000 };
    constexpr DungeonKit::BarSpec kLustBar{ .spell = SPELL_BLOODLUST_BAR, .tag = BAR_BLOODLUST, .name = "bloodlust",
        .kickable = true, .retryMs = 1000 };
    constexpr DungeonKit::BarSpec kHookBar{ .spell = SPELL_MEAT_HOOK_BAR, .tag = BAR_MEAT_HOOK, .name = "meat-hook",
        .kickable = false, .retryMs = 1000 };
    constexpr DungeonKit::BarSpec kCleaverBar{ .spell = SPELL_CLEAVER_BAR, .tag = BAR_CLEAVER, .name = "cleaver",
        .kickable = false, .retryMs = 1000 };
    constexpr DungeonKit::BarSpec kBelchBar{ .spell = SPELL_BELCH_BAR, .tag = BAR_BELCH, .name = "putrid-belch",
        .kickable = false, .retryMs = 1000 };

    Milliseconds Ms(uint64 ms)
    {
        return Milliseconds(ms);
    }

    Position ToPos(Point3 const& p)
    {
        return Position(p.x, p.y, p.z, p.o);
    }

    // A stock or wave creature in the room box (IdolHostileArena: IdolArena cut to DC's z band): the start's hostile
    // count (section 7 #21 A) and Bloodlust's pack. Never the doorways: DC's 40 yd Idol clear (z 49.6-60.6) reaches
    // every point of this box, while the stock packs 12-17 yd past the NW and SW doorways stay outside it (F-1b's
    // request 1).
    bool InHostileRoom(WorldObject const* o)
    {
        static DungeonKit::Arena const room = IdolHostileArena();
        return o && o->IsInWorld() && room.Contains(DungeonKit::PlaneOf(o), o->GetPositionZ());
    }

    // A player in the room for the whole event: IdolArena plus the NW and SW doorways (IdolWipeArena). The user: a
    // doorway counts as inside (R-1-A Q2 for the wipe, RF-1 Q1 B for Oven Heat, Flame Spit, the Breath, Flame Strike,
    // the Chef's picks, the wave targeting and the starter).
    bool InPlayerRoom(WorldObject const* o)
    {
        static DungeonKit::Arena const playerRoom = IdolWipeArena();
        return o && o->IsInWorld() && playerRoom.Contains(DungeonKit::PlaneOf(o), o->GetPositionZ());
    }

    bool Hittable(Player const* player, WorldObject const* ref)
    {
        return player && ref && player->IsInWorld() && player->IsAlive() && !player->IsGameMaster()
            && player->GetMap() == ref->GetMap();
    }

    // The living players (not game masters) in the room or its NW / SW doorways (InPlayerRoom).
    std::vector<Player*> RoomPlayers(WorldObject const* ref)
    {
        std::vector<Player*> out;
        if (!ref || !ref->IsInWorld())
            return out;
        for (MapReference const& r : ref->GetMap()->GetPlayers())
            if (Player* player = r.GetSource(); Hittable(player, ref) && InPlayerRoom(player))
                out.push_back(player);
        return out;
    }

    // `count` distinct random room players, the tank included (the spec's "random player").
    std::vector<Player*> PickRoomPlayers(WorldObject const* ref, uint32 count)
    {
        std::vector<Player*> all = RoomPlayers(ref);
        for (std::size_t i = all.size(); i > 1; --i)
            std::swap(all[i - 1], all[urand(0, uint32(i - 1))]);
        if (all.size() > count)
            all.resize(count);
        return all;
    }

    Player* NearestRoomPlayer(Creature const* from)
    {
        Player* best = nullptr;
        float bestYd = 0.f;
        for (Player* player : RoomPlayers(from))
        {
            float const yd = from->GetExactDist2d(player);
            if (!best || yd < bestYd)
            {
                best = player;
                bestYd = yd;
            }
        }
        return best;
    }

    Player* FarthestRoomPlayer(Creature const* from)
    {
        Player* best = nullptr;
        float bestYd = 0.f;
        for (Player* player : RoomPlayers(from))
        {
            float const yd = from->GetExactDist2d(player);
            if (!best || yd > bestYd)
            {
                best = player;
                bestYd = yd;
            }
        }
        return best;
    }

    // A wave unit (summoned by the mouth, not a BossAI) is not zoned in: it takes every room player on its threat
    // list and goes for the nearest. Never Belnistrasz (he is immune and unselectable during the ritual).
    void EngageRoom(Creature* add)
    {
        if (!add || !add->IsAlive() || !add->IsAIEnabled)
            return;
        for (Player* player : RoomPlayers(add))
            add->EngageWithTarget(player);
        if (Player* nearest = NearestRoomPlayer(add))
            add->AI()->AttackStart(nearest);
    }

    // A floor spot within `jitter` of an exit (rule 82: the exit itself is the fallback). The exits lie on the room's
    // rim (NW and SW just outside IdolArena's box), so no arena filter.
    Position SpotNear(WorldObject const* ref, Point3 const& at, float jitter)
    {
        DungeonKit::FloorSpotRules rules;
        rules.near = at.XY();
        rules.minRange = 0.f;
        rules.maxRange = jitter;
        rules.tries = 12;
        DungeonKit::FloorProbe probe;
        probe.z = at.z;
        if (std::optional<Position> const spot = DungeonKit::PickFloorSpot(ref, nullptr, rules, probe, { at.XY() }))
            return *spot;
        return DungeonKit::ToPosition(at.XY(), at.z);
    }

    // Every aura of the ritual on the map's players (the wipe end, the win, a GM reset).
    void ClearRitualAuras(Map* map)
    {
        if (!map)
            return;
        for (MapReference const& ref : map->GetPlayers())
            if (Player* player = ref.GetSource())
            {
                player->RemoveAurasDueToSpell(SPELL_OVEN_HEAT);
                player->RemoveAurasDueToSpell(SPELL_BREATH_MARK);
                player->RemoveAurasDueToSpell(SPELL_BELCH_MARK);
            }
    }

    // The Meat Hook's resolve: the first player in the line (the nearest to where the Chef stood at the wind-up) takes
    // the hit and is pulled to his feet; his or her pet comes along (rule 110). Map and guids only (the registry calls
    // it on the map's own update).
    void HookResolved(Map* map, ObjectGuid chefGuid, ObjectGuid ownerGuid, bool heroic, Position const& origin,
        std::vector<ObjectGuid> const& hits)
    {
        if (!map)
            return;
        Creature* chef = map->GetCreature(chefGuid);
        Creature* owner = map->GetCreature(ownerGuid);
        if (!chef || !chef->IsAlive() || !owner)
            return;
        Player* first = nullptr;
        float bestYd = 0.f;
        for (ObjectGuid const& guid : hits)
        {
            Player* player = ObjectAccessor::GetPlayer(map, guid);
            if (!Hittable(player, chef))
                continue;
            float const yd = player->GetExactDist2d(origin.GetPositionX(), origin.GetPositionY());
            if (!first || yd < bestYd)
            {
                first = player;
                bestYd = yd;
            }
        }
        if (!first)
        {
            DungeonKit::LogMechanic(kLogDungeon, kKey, "meat-hook-miss", Acore::StringFormat("in-line={}",
                hits.size()));
            return;
        }
        DungeonKit::RegistryHitSpec spec;
        spec.pct = Tune::kHookPct(heroic);
        spec.tankPct = Tune::kHookPct(heroic);
        spec.school = SPELL_SCHOOL_NORMAL;
        spec.spellId = SPELL_MEAT_HOOK;
        spec.weakened = true;
        spec.tag = TAG_MEAT_HOOK;
        DungeonKit::RegistryHit(owner, GuidSet{ first->GetGUID() }, spec);
        Position const land = chef->GetNearPosition(Tune::kHookLandYd, 0.f);
        DungeonKit::JumpTo(first, land, Tune::kHookSpeedXY, Tune::kHookMinSpeedZ, SPELL_MEAT_HOOK_LOOK, chef);
        if (Pet* pet = first->GetPet(); pet && pet->IsAlive() && pet->IsInWorld())
            DungeonKit::JumpTo(pet, land, Tune::kHookSpeedXY, Tune::kHookMinSpeedZ);
        DungeonKit::LogMechanic(kLogDungeon, kKey, "meat-hook", Acore::StringFormat("first={} in-line={} pull={:.1f}yd "
            "heroic={}", first->GetName(), hits.size(), bestYd, heroic ? 1 : 0));
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// The idol's mouth (301975): the registry owner, the summoner, the Breath's speaker. Hostile, passive, never selectable
// or attackable (KIT_HELPER), hanging at the mouth fire. The controller drives it.
// ---------------------------------------------------------------------------------------------------------------------
struct npc_rfd_idol_mouth_rework : public ScriptedAI
{
    explicit npc_rfd_idol_mouth_rework(Creature* creature) : ScriptedAI(creature) { }

    void Reset() override
    {
        me->SetReactState(REACT_PASSIVE);
        me->SetDisableGravity(true);
    }

    void AttackStart(Unit* /*who*/) override { }
    void MoveInLineOfSight(Unit* /*who*/) override { }
    void EnterEvadeMode(EvadeReason /*why*/) override { }
    void UpdateAI(uint32 /*diff*/) override { }
};

// ---------------------------------------------------------------------------------------------------------------------
// The wave units (Patron, Flamecaller, Captain, Chef): one AI, by entry. Summoned by the mouth (their shapes are its),
// joined by the controller; on heroic, Patrons called after Plaguemaw walk to him to be eaten.
// ---------------------------------------------------------------------------------------------------------------------
struct npc_rfd_idol_wave_rework : public ScriptedAI
{
    explicit npc_rfd_idol_wave_rework(Creature* creature) : ScriptedAI(creature), _bars(kLogDungeon, kWaveLogKey) { }

    void Reset() override
    {
        _bars.Cancel(me);
        _bars.Reset();
        DropShapes();
        _clock = 0;
        _armed = false;
        _strikeAt = _stokeAt = _lustAt = _commandAt = _hookAt = _cleaverAt = kNever;
    }

    void JustDied(Unit* /*killer*/) override
    {
        _bars.Reset();
        DropShapes();
        if (_walkerMode && me->IsInWorld())
            _walker.Stop(me);
    }

    // From the controller, right after the summon.
    void Join(bool heroic, ObjectGuid owner, ObjectGuid controller, Creature* walkTo)
    {
        _heroic = heroic;
        _owner = owner;
        _controller = controller;
        switch (me->GetEntry())
        {
            case NPC_CAPTAIN:
                me->CastSpell(me, SPELL_BATTLE_COMMAND, true);     // the banner (look); the pulse is the script's
                break;
            case NPC_CHEF:
                me->SetVirtualItem(0, kChefWeaponItem);
                break;
            default:
                break;
        }
        if (walkTo)
            Walk(walkTo);
    }

    // ID1 heroic: a Patron called after Plaguemaw walks to him, passive (Hungry: the bots' control target).
    void Walk(Creature* plaguemaw)
    {
        _walkerMode = true;
        me->SetReactState(REACT_PASSIVE);
        me->CastSpell(me, SPELL_HUNGRY, true);
        DungeonKit::WalkSpec spec;
        spec.reach = Tune::kWalkerReachYd;
        spec.onArrive = [](Creature* walker, WorldObject* /*target*/)
        {
            DungeonKit::LogMechanic(kLogDungeon, kKey, "patron-reached", Acore::StringFormat("patron={} hp={:.0f}",
                walker->GetGUID().GetCounter(), walker->GetHealthPct()));
        };
        _walker.Start(me, plaguemaw, spec);
    }

    bool IsWalker() const { return _walkerMode; }
    bool IsEaten() const { return _eaten; }

    // ID6: Plaguemaw claims this unit as his meal (the Feast pulls it in).
    void BeEaten()
    {
        _eaten = true;
        _bars.Cancel(me);
        DropShapes();
        if (_walkerMode)
            _walker.Stop(me);
        me->AttackStop();
        me->SetReactState(REACT_PASSIVE);
        me->GetMotionMaster()->Clear();
    }

    // The meal failed (it was too slow to pull, or Plaguemaw died): back to the fight.
    void Release()
    {
        _eaten = false;
        if (_walkerMode)
            return;     // a walker stands where it was dropped (Plaguemaw is gone or will eat it next time)
        me->SetReactState(REACT_AGGRESSIVE);
        EngageRoom(me);
    }

    void JustEngagedWith(Unit* who) override
    {
        ScriptedAI::JustEngagedWith(who);
        if (!_armed && !_walkerMode)
            Arm();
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

    void UpdateAI(uint32 diff) override
    {
        RazorfenDownsRework::NoAssist(me);      // rule 29: every boss add, every tick
        if (auto r = _bars.Check(me))           // every tick, before any gate (rule 86)
            OnBarEnded(*r);
        if (_eaten)
            return;     // the Feast moves it
        if (_walkerMode)
        {
            _walker.Update(me, diff);
            return;
        }
        if (!UpdateVictim())
            return;
        _clock += diff;
        switch (me->GetEntry())
        {
            case NPC_FLAMECALLER:
                UpdateFlamecaller();
                break;
            case NPC_CAPTAIN:
                UpdateCaptain();
                break;
            case NPC_CHEF:
                UpdateChef();
                break;
            default:
                break;
        }
        if (!_bars.Busy(me))
            DoMeleeAttackIfReady();
    }

private:
    void Arm()
    {
        _armed = true;
        _clock = 0;
        switch (me->GetEntry())
        {
            case NPC_FLAMECALLER:
                _strikeAt = Tune::kStrikeFirstMs;
                _stokeAt = _heroic ? uint64(Tune::kStokeFirstMs) : kNever;
                break;
            case NPC_CAPTAIN:
                _commandAt = 0;
                _lustAt = _heroic ? uint64(Tune::kLustFirstMs) : kNever;
                break;
            case NPC_CHEF:
                _hookAt = Tune::kHookFirstMs;
                _cleaverAt = Tune::kCleaverFirstMs;
                break;
            default:
                break;
        }
    }

    Creature* Owner() const
    {
        return _owner ? ObjectAccessor::GetCreature(*me, _owner) : nullptr;
    }

    void Log(char const* what, std::string const& detail) const
    {
        DungeonKit::LogMechanic(kLogDungeon, kKey, what, Acore::StringFormat("unit={} entry={} t={}s {}",
            me->GetGUID().GetCounter(), me->GetEntry(), _clock / 1000, detail));
    }

    void DropShape(MechanicHandle& h)
    {
        if (h)
            if (Creature* owner = Owner())
                Mechanic::Cancel(owner, h);
        h = {};
    }

    void DropShapes()
    {
        DropShape(_strikeCircle);
        DropShape(_hookLine);
        DropShape(_cleaverCone);
    }

    // ---- Flamecaller: Flame Strike (kick), heroic Stoke the Oven (kick) ----
    void UpdateFlamecaller()
    {
        if (_bars.Busy(me))
            return;
        if (_clock >= _stokeAt)
        {
            if (_bars.Start(me, nullptr, kStokeBar) == DungeonKit::BarStart::Started)
            {
                _stokeAt = _clock + Tune::kStokeEveryMs;
                Log("stoke-start", "");
            }
            else
                _stokeAt = _clock + DungeonKit::BarLatch::RetryMs(kStokeBar);
            return;
        }
        if (_clock >= _strikeAt)
            StartStrike();
    }

    void StartStrike()
    {
        Creature* owner = Owner();
        std::vector<Player*> const picks = PickRoomPlayers(me, 1);
        Player* target = picks.empty() ? nullptr : picks.front();
        if (!owner || !target || me->GetExactDist2d(target) > Tune::kCasterRangeYd)
        {
            _strikeAt = _clock + DungeonKit::BarLatch::RetryMs(kStrikeBar);
            return;
        }
        if (_bars.Start(me, nullptr, kStrikeBar) != DungeonKit::BarStart::Started)
        {
            _strikeAt = _clock + DungeonKit::BarLatch::RetryMs(kStrikeBar);
            return;
        }
        _strikeAt = _clock + Tune::kStrikeEveryMs;
        float const pct = Tune::kStrikePct(_heroic);
        MechanicRef ref = Mechanic::Circle(owner, target->GetPosition(), Tune::kStrikeRadiusYd,
            Ms(Tune::kStrikeCastMs));
        ref.Damage(pct).TankDamage(pct).School(SPELL_SCHOOL_FIRE).Spell(SPELL_FLAME_STRIKE).Weakened()
            .Within(FloorBounds(SLOT_IDOL)).Tag(TAG_FLAME_STRIKE);
        _strikeCircle = ref.Handle();
        Log("flame-strike-start", Acore::StringFormat("target={} pct={:.0f}", target->GetName(), pct));
    }

    // ---- Captain: Battle Command (a pulse), heroic Bloodlust (kick, purge) ----
    void UpdateCaptain()
    {
        if (_clock >= _commandAt)
        {
            _commandAt = _clock + Tune::kCommandPulseMs;
            PulseCommand();
        }
        if (_bars.Busy(me) || _clock < _lustAt)
            return;
        if (_bars.Start(me, nullptr, kLustBar) == DungeonKit::BarStart::Started)
        {
            _lustAt = kNever;   // OnBarEnded sets the retry
            Log("bloodlust-start", "");
        }
        else
            _lustAt = _clock + DungeonKit::BarLatch::RetryMs(kLustBar);
    }

    void PulseCommand()
    {
        std::list<Creature*> patrons;
        me->GetCreatureListWithEntryInGrid(patrons, NPC_PATRON, Tune::kCommandRangeYd);
        int32 const pct = Tune::kCommandPct(_heroic);
        for (Creature* patron : patrons)
            if (patron->IsAlive() && patron->IsInWorld())
                me->CastCustomSpell(patron, SPELL_COMMANDED, &pct, nullptr, nullptr, true);
    }

    void LandBloodlust()
    {
        std::list<Creature*> pack;
        me->GetCreatureListWithEntryInGrid(pack, std::vector<uint32>{ NPC_PATRON, NPC_FLAMECALLER },
            Tune::kLustRangeYd);
        uint32 n = 0;
        for (Creature* unit : pack)
            if (unit->IsAlive() && unit->IsInWorld() && InHostileRoom(unit))
            {
                me->CastSpell(unit, SPELL_BLOODLUST, true);
                ++n;
            }
        Log("bloodlust", Acore::StringFormat("buffed={}", n));
    }

    // ---- The Chef: Meat Hook, Cleaver (both must land) ----
    void UpdateChef()
    {
        if (_bars.Busy(me))
            return;
        if (_clock >= _hookAt)
        {
            StartHook();
            return;
        }
        if (_clock >= _cleaverAt)
            StartCleaver();
    }

    void StartHook()
    {
        Creature* owner = Owner();
        Player* target = FarthestRoomPlayer(me);
        if (!owner || !target)
        {
            _hookAt = _clock + DungeonKit::BarLatch::RetryMs(kHookBar);
            return;
        }
        me->SetFacingToObject(target);
        if (_bars.Start(me, nullptr, kHookBar) != DungeonKit::BarStart::Started)
        {
            _hookAt = _clock + DungeonKit::BarLatch::RetryMs(kHookBar);
            return;
        }
        _hookAt = _clock + Tune::kHookEveryMs;
        // Locked at the wind-up: from where he stands through where the mark stands, kHookOverrunYd past it.
        Position const from = me->GetPosition();
        float const dx = target->GetPositionX() - from.GetPositionX();
        float const dy = target->GetPositionY() - from.GetPositionY();
        float const len = std::max(0.1f, std::sqrt(dx * dx + dy * dy));
        Position const to(target->GetPositionX() + dx / len * Tune::kHookOverrunYd,
            target->GetPositionY() + dy / len * Tune::kHookOverrunYd, target->GetPositionZ());
        Map* map = me->GetMap();
        ObjectGuid const chef = me->GetGUID();
        ObjectGuid const ownerGuid = _owner;
        bool const heroic = _heroic;
        MechanicRef ref = Mechanic::Line(owner, from, to, Tune::kHookWidthYd, Ms(Tune::kHookWindMs));
        ref.Within(FloorBounds(SLOT_IDOL)).Tag(TAG_MEAT_HOOK_LINE)
            .OnResolve([map, chef, ownerGuid, heroic, from](BossMechanics::ResolveResult const& r)
            {
                HookResolved(map, chef, ownerGuid, heroic, from, r.hits);
            });
        _hookLine = ref.Handle();
        Talk(YELL_MEAT_HOOK, target);
        Log("meat-hook-start", Acore::StringFormat("mark={} length={:.1f}", target->GetName(), len
            + Tune::kHookOverrunYd));
    }

    void StartCleaver()
    {
        Creature* owner = Owner();
        if (!owner || !me->GetVictim())
        {
            _cleaverAt = _clock + DungeonKit::BarLatch::RetryMs(kCleaverBar);
            return;
        }
        if (_bars.Start(me, nullptr, kCleaverBar) != DungeonKit::BarStart::Started)
        {
            _cleaverAt = _clock + DungeonKit::BarLatch::RetryMs(kCleaverBar);
            return;
        }
        _cleaverAt = _clock + Tune::kCleaverEveryMs;
        float const pct = Tune::kCleaverPct(_heroic);
        MechanicRef ref = Mechanic::Cone(owner, me, Tune::kCleaverAngleDeg, Tune::kCleaverLengthYd,
            Ms(Tune::kCleaverWindMs), BossMechanics::TankExempt::Yes);
        ref.Damage(pct).TankDamage(pct).School(SPELL_SCHOOL_NORMAL).Spell(SPELL_CLEAVER).Weakened()
            .Within(FloorBounds(SLOT_IDOL)).Tag(TAG_CLEAVER);
        _cleaverCone = ref.Handle();
        Log("cleaver-start", Acore::StringFormat("victim={}", me->GetVictim()->GetName()));
    }

    void OnBarEnded(DungeonKit::BarResult const& r)
    {
        switch (r.tag)
        {
            case BAR_FLAME_STRIKE:
                if (r.Landed())
                {
                    _strikeCircle = {};     // the circle resolves on its own clock
                    return;
                }
                DropShape(_strikeCircle);
                if (r.CountsAsKick())
                    Log("flame-strike-kicked", "");
                else if (r.retryMs)
                    _strikeAt = _clock + r.retryMs;
                return;
            case BAR_STOKE:
                if (r.Landed())
                {
                    if (Creature* controller = _controller ? ObjectAccessor::GetCreature(*me, _controller) : nullptr)
                        if (controller->IsAIEnabled)
                            controller->AI()->DoAction(kActionStokeLanded);
                    Log("stoke-landed", "");
                }
                else if (r.CountsAsKick())
                    Log("stoke-kicked", "");
                else if (r.retryMs)
                    _stokeAt = _clock + r.retryMs;
                return;
            case BAR_BLOODLUST:
                if (r.Landed())
                {
                    LandBloodlust();
                    _lustAt = kNever;
                }
                else if (r.CountsAsKick())
                {
                    _lustAt = _clock + Tune::kLustRetryMs;
                    Log("bloodlust-kicked", Acore::StringFormat("retry={}s", Tune::kLustRetryMs / 1000));
                }
                else
                    _lustAt = _clock + (r.retryMs ? r.retryMs : DungeonKit::BarLatch::RetryMs(kLustBar));
                return;
            case BAR_MEAT_HOOK:
                if (r.Landed())
                {
                    _hookLine = {};         // the line's resolve lands the hit and the pull
                    return;
                }
                DropShape(_hookLine);
                if (r.retryMs)
                    _hookAt = _clock + r.retryMs;
                return;
            case BAR_CLEAVER:
                if (r.Landed())
                {
                    _cleaverCone = {};
                    return;
                }
                DropShape(_cleaverCone);
                if (r.retryMs)
                    _cleaverAt = _clock + r.retryMs;
                return;
            default:
                return;
        }
    }

    DungeonKit::BarLatch _bars;
    DungeonKit::Walker _walker;
    ObjectGuid _owner;
    ObjectGuid _controller;
    MechanicHandle _strikeCircle;
    MechanicHandle _hookLine;
    MechanicHandle _cleaverCone;
    uint64 _clock = 0;                  // ms since it engaged
    uint64 _strikeAt = kNever;
    uint64 _stokeAt = kNever;
    uint64 _lustAt = kNever;
    uint64 _commandAt = kNever;
    uint64 _hookAt = kNever;
    uint64 _cleaverAt = kNever;
    bool _heroic = false;
    bool _armed = false;
    bool _walkerMode = false;
    bool _eaten = false;
};

// ---------------------------------------------------------------------------------------------------------------------
// The controller (Belnistrasz): the gossip start, the clock, the waves, the idol's attacks, the wipe and the win
// ---------------------------------------------------------------------------------------------------------------------

struct npc_belnistrasz_rework : public ScriptedAI
{
    enum class TestMechanic : uint8
    {
        Start,
        Wave,
        Spit,
        Breath,
        Plaguemaw,
        Reset,
    };

    explicit npc_belnistrasz_rework(Creature* creature) : ScriptedAI(creature), _summons(creature) { }

    // Never in combat: the ritual lives in its own fields.
    void Reset() override { }

    void sGossipHello(Player* player) override
    {
        if (!player || !Offered())
            return;     // the default menu (Q's text, no option) is already up
        player->PlayerTalkClass->ClearMenus();
        player->PlayerTalkClass->GetGossipMenu().SetMenuId(kGossipMenu);
        player->PrepareQuestMenu(me->GetGUID());
        AddGossipItemFor(player, GOSSIP_ICON_CHAT, std::string(kOptionBegin), GOSSIP_SENDER_MAIN, kGossipActionBegin);
        SendGossipMenuFor(player, player->GetGossipTextId(kGossipMenu, me), me->GetGUID());
    }

    void sGossipSelect(Player* player, uint32 /*menuId*/, uint32 gossipListId) override
    {
        if (!player)
            return;
        uint32 const action = player->PlayerTalkClass->GetGossipOptionAction(gossipListId);
        CloseGossipMenuFor(player);
        if (action != kGossipActionBegin)
            return;
        uint32 const hostiles = HostilesInRoom(player);
        StartRefusal const why = StartCheck(Offered(), hostiles, player->IsAlive() && InPlayerRoom(player));
        if (why != StartRefusal::None)
        {
            if (why == StartRefusal::Hostiles)
                Talk(SAY_ROOM_NOT_CLEAR, player);
            DungeonKit::LogMechanic(kLogDungeon, kKey, "start-refused", Acore::StringFormat("by={} bot={} why={} "
                "hostiles={} slot={}", player->GetName(), IsBotPlayer(player) ? 1 : 0, uint32(why), hostiles,
                SlotState(RfdInstance(me), SLOT_IDOL)));
            return;
        }
        StartRitual(player, "gossip");
    }

    void DoAction(int32 action) override
    {
        if (action == kActionStokeLanded)
        {
            if (!_running)
                return;
            ++_stokes;
            UpdateHeatClock("stoke");
            return;
        }
        if (action != Idol::kActionPlaguemawDied)
            return;
        InstanceScript* instance = RfdInstance(me);
        if (!instance)
            return;
        uint32 const credited = CreditQuest();
        DungeonKit::LogMechanic(kLogDungeon, kKey, "end", Acore::StringFormat("plaguemaw dead: slot 4 DONE t={}s "
            "running={} credited={} heat={} stokes={} waves={} walkers={}", _now / 1000, _running ? 1 : 0, credited,
            _heat, _stokes, _wavesSent, _walkerCalls));
        if (_running)
        {
            Talk(SAY_RITUAL_DONE);
            Finish(true);
        }
        instance->SetBossState(SLOT_IDOL, DONE);
    }

    void UpdateAI(uint32 diff) override
    {
        if (!_running)
            return;
        _now += diff;
        _tickMs += diff;
        if (_tickMs >= Tune::kTickMs)
        {
            _tickMs = 0;
            if (CheckWipe())
                return;
            SyncHeat();
            Nudge();
        }
        while (_running && _wavesSent < kWaveCount && _now >= WaveDueMs(_wavesSent))
            SendWave("timer");
        if (!_plaguemawSent && _now >= Tune::kPlaguemawAtMs)
            SendPlaguemaw("timer");
        UpdateHeatClock("clock");
        if (_now >= _spitAt)
        {
            FlameSpit("timer");
            _spitAt = _now + Tune::kSpitEveryMs(_heroic);
        }
        if (_now >= _breathAt)
        {
            Breath("timer");
            _breathAt = _now + Tune::kBreathEveryMs(_heroic);
        }
        if (_heroic && _plaguemawSent && _now >= WalkersDueMs(_walkerCalls))
            SendWalkers();
        RunPending();
    }

    // `.dbtest rfd idol` entry points
    std::string TestFire(TestMechanic mechanic)
    {
        if (mechanic == TestMechanic::Start)
        {
            if (_running)
                return "The ritual is already running.";
            if (!StartRitual(nullptr, "gm"))
                return "No start: slot 4 is not NOT_STARTED (`.dbtest rfd slot` reopens it) or the summon failed.";
            return {};
        }
        if (!_running)
            return "The ritual is not running (`.dbtest rfd idol start`).";
        switch (mechanic)
        {
            case TestMechanic::Wave:
                if (_wavesSent >= kWaveCount)
                    return "All four waves are out.";
                SendWave("test");
                break;
            case TestMechanic::Spit:
                FlameSpit("test");
                break;
            case TestMechanic::Breath:
                Breath("test");
                break;
            case TestMechanic::Plaguemaw:
                if (_plaguemawSent)
                    return "Plaguemaw is already out.";
                SendPlaguemaw("test");
                break;
            case TestMechanic::Reset:
                Wipe("gm");
                break;
            default:
                break;
        }
        return {};
    }

    bool HeroicNumbers() const { return _heroic; }

    std::string TestState() const
    {
        InstanceScript const* instance = RfdInstance(me);
        return Acore::StringFormat("running={} t={}s heroic={} slot={} waves={}/{} plaguemaw={} units={} heat={} "
            "stokes={} walker-calls={} next-spit={}s next-breath={}s wipe-ms={}", _running ? 1 : 0, _now / 1000,
            _heroic ? 1 : 0, SlotState(instance, SLOT_IDOL), _wavesSent, kWaveCount, _plaguemawSent ? 1 : 0,
            _units.CountAlive(me), _heat, _stokes, _walkerCalls, _spitAt == kNever ? 0 : _spitAt / 1000,
            _breathAt == kNever ? 0 : _breathAt / 1000, _wipeMs);
    }

private:
    struct PendingFat
    {
        uint64 at;
        Position pos;
    };

    struct PendingSpit
    {
        uint64 at;
        Position pos;
    };

    struct PendingBreath
    {
        uint64 at;
        float facing;
    };

    bool Offered() const
    {
        return StartOffered(SlotState(RfdInstance(me), SLOT_IDOL), _running, me->IsAlive());
    }

    Creature* Mouth() const
    {
        return _mouth ? ObjectAccessor::GetCreature(*me, _mouth) : nullptr;
    }

    void Log(char const* what, std::string const& detail) const
    {
        DungeonKit::LogMechanic(kLogDungeon, kKey, what, Acore::StringFormat("t={}s {}", _now / 1000, detail));
    }

    // Section 7 #21 A: a living hostile stock unit in the room box (the stock trash the group clears first; the
    // unpadded IdolHostileArena, inside DC's clear, InHostileRoom).
    uint32 HostilesInRoom(Player* player) const
    {
        std::list<Unit*> found;
        Acore::AnyUnfriendlyUnitInObjectRangeCheck check(me, player, kHostileSearchYd);
        Acore::UnitListSearcher<Acore::AnyUnfriendlyUnitInObjectRangeCheck> searcher(me, found, check);
        Cell::VisitObjects(me, searcher, kHostileSearchYd);
        uint32 n = 0;
        for (Unit* unit : found)
            if (unit->IsCreature() && unit->IsAlive() && !unit->IsControlledByPlayer() && InHostileRoom(unit)
                && unit->IsHostileTo(player) && unit->GetCreatureType() != CREATURE_TYPE_CRITTER
                && player->IsValidAttackTarget(unit))
                ++n;
        return n;
    }

    bool StartRitual(Player* starter, char const* why)
    {
        InstanceScript* instance = RfdInstance(me);
        if (!instance || _running)
            return false;
        if (SettledSlotState(instance->GetBossState(SLOT_IDOL)) != DungeonKit::State::NotStarted)
            return false;
        instance->SetBossState(SLOT_IDOL, IN_PROGRESS);
        if (instance->GetBossState(SLOT_IDOL) != IN_PROGRESS)
        {
            DungeonKit::LogMechanic(kLogDungeon, kKey, "start-refused", "the instance kept slot 4");
            return false;
        }
        Creature* mouth = me->SummonCreature(NPC_MOUTH, ToPos(kIdolMouth), TEMPSUMMON_MANUAL_DESPAWN);
        if (!mouth)
        {
            instance->SetBossState(SLOT_IDOL, NOT_STARTED);
            return false;
        }
        Creature* oven = me->SummonCreature(NPC_OVEN, ToPos(kIdolOven), TEMPSUMMON_MANUAL_DESPAWN);
        _mouth = mouth->GetGUID();
        _oven = oven ? oven->GetGUID() : ObjectGuid::Empty;
        _heroic = IsHeroicMap(me);
        BossMechanics::EncounterOptions options;
        options.bossStateId = SLOT_IDOL;
        Mechanic::BeginEncounter(mouth, options);
        Describe(mouth);

        _running = true;
        _now = 0;
        _tickMs = 0;
        _wipeMs = 0;
        _wavesSent = 0;
        _plaguemawSent = false;
        _plaguemaw.Clear();
        _heat = 0;
        _stokes = 0;
        _walkerCalls = 0;
        _spitAt = Tune::kSpitFirstMs;
        _breathAt = Tune::kBreathFirstMs;
        _fats.clear();
        _spits.clear();
        _breaths.clear();
        _units.Clear();
        _summons.clear();
        RitualLook(true);
        Log("start", Acore::StringFormat("why={} by={} heroic={}", why, starter ? starter->GetName() : "gm",
            _heroic ? 1 : 0));
        return true;
    }

    // Belnistrasz during the ritual (spec S:260): cannot be attacked, healed or selected; channels at the mouth.
    void RitualLook(bool on)
    {
        UnitFlags const flags = UnitFlags(UNIT_FLAG_NON_ATTACKABLE | UNIT_FLAG_NOT_SELECTABLE);
        if (on)
        {
            me->SetUnitFlag(flags);
            me->SetImmuneToAll(true);
            me->ReplaceAllNpcFlags(UNIT_NPC_FLAG_NONE);
            me->SetFacingTo(kChannelPoint.o);
            me->SetEmoteState(EMOTE_STATE_SPELL_CHANNEL_DIRECTED);
            return;
        }
        me->RemoveUnitFlag(flags);
        me->SetImmuneToAll(false);
        me->ReplaceAllNpcFlags(NPCFlags(me->GetCreatureTemplate()->npcflag));
        me->SetEmoteState(EMOTE_ONESHOT_NONE);
    }

    // Boss data on the mouth's encounter (the only described one).
    void Describe(Creature* mouth)
    {
        using BossMechanics::Who;
        BossMechanics::Descriptor d;
        d.targets.emplace_back(uint32(NPC_CAPTAIN), kPrioCaptain, Who::Dps);
        d.targets.emplace_back(uint32(NPC_FLAMECALLER), kPrioFlamecaller, Who::Dps);
        d.targets.emplace_back(uint32(NPC_PATRON), kPrioPatron, Who::Dps);
        d.targets.emplace_back(uint32(NPC_CHEF), kPrioChef, Who::Dps);
        d.targets.emplace_back(uint32(kPlaguemawEntry), kPrioPlaguemaw, Who::Dps);
        d.interrupts.emplace_back(uint32(NPC_FLAMECALLER), uint32(SPELL_FLAME_STRIKE_BAR), kKickFlameStrike,
            Ms(Tune::kStrikeEveryMs));
        if (_heroic)
        {
            d.interrupts.emplace_back(uint32(NPC_CAPTAIN), uint32(SPELL_BLOODLUST_BAR), kKickBloodlust,
                Ms(Tune::kLustRetryMs));
            d.interrupts.emplace_back(uint32(NPC_FLAMECALLER), uint32(SPELL_STOKE_BAR), kKickStoke,
                Ms(Tune::kStokeEveryMs));
            d.purges.emplace_back(uint32(NPC_PATRON), uint32(SPELL_BLOODLUST), uint8(1));
            d.purges.emplace_back(uint32(NPC_FLAMECALLER), uint32(SPELL_BLOODLUST), uint8(1));
            std::uint8_t const kinds = BossMechanics::ControlBit(BossMechanics::ControlKind::Slow)
                | BossMechanics::ControlBit(BossMechanics::ControlKind::Root)
                | BossMechanics::ControlBit(BossMechanics::ControlKind::Stun);
            d.controls.push_back(BossMechanics::ControlEntry::Kinds(NPC_PATRON, kinds).WhileAura(SPELL_HUNGRY));
        }
        d.dispels.emplace_back(uint32(SPELL_PUTRID_STENCH), uint8(1));
        Mechanic::Describe(mouth, std::move(d));
        RazorfenDownsKit::PreHeal(mouth, SPELL_BELCH_MARK, Tune::kPreHealPct);     // P8 (after Describe replaces)
    }

    // ---- ID1 the waves ----
    std::size_t Summon(uint32 entry, uint32 count, uint32 exit, Creature* walkTo)
    {
        Creature* mouth = Mouth();
        if (!mouth || !count)
            return 0;
        std::vector<Position> spots;
        for (uint32 i = 0; i < count; ++i)
            spots.push_back(SpotNear(mouth, kIdolExits[exit], Tune::kExitJitterYd));
        DungeonKit::WaveSpec spec;
        spec.entry = entry;
        spec.health = HealthOf(entry, _heroic);
        spec.type = TEMPSUMMON_CORPSE_TIMED_DESPAWN;
        spec.despawn = Ms(Tune::kAddCorpseMs);
        spec.passive = walkTo != nullptr;
        spec.track = true;
        std::vector<Creature*> const adds = DungeonKit::SummonWave(mouth, spec, spots, _summons);
        for (Creature* add : adds)
        {
            _units.Add(add);
            if (auto* ai = add->IsAIEnabled ? dynamic_cast<npc_rfd_idol_wave_rework*>(add->AI()) : nullptr)
                ai->Join(_heroic, _mouth, me->GetGUID(), walkTo);
            if (!walkTo)
                EngageRoom(add);
        }
        return adds.size();
    }

    void SendWave(char const* why)
    {
        uint32 const index = _wavesSent++;
        WaveMix const mix = Wave(index, _heroic);
        uint32 const exit = WaveExit(index);
        std::size_t n = 0;
        n += Summon(NPC_CAPTAIN, mix.captains, exit, nullptr);
        n += Summon(NPC_CHEF, mix.chefs, exit, nullptr);
        n += Summon(NPC_FLAMECALLER, mix.flamecallers, exit, nullptr);
        n += Summon(NPC_PATRON, mix.patrons, exit, nullptr);
        Talk(uint8(SAY_RITUAL_START + index));
        Log("wave", Acore::StringFormat("why={} n={} exit={} summoned={}/{} health={} standing={}", why, index + 1,
            exit, n, mix.Total(), WaveHealth(mix, _heroic), _units.CountAlive(me)));
    }

    void SendPlaguemaw(char const* why)
    {
        _plaguemawSent = true;
        Creature* mouth = Mouth();
        if (!mouth)
            return;
        DungeonKit::WaveSpec spec;
        spec.entry = kPlaguemawEntry;
        spec.health = Tune::kHealth(_heroic);
        spec.type = TEMPSUMMON_CORPSE_TIMED_DESPAWN;
        spec.despawn = Ms(Tune::kPlaguemawCorpseMs);
        spec.track = true;
        std::vector<Creature*> const out = DungeonKit::SummonWave(mouth, spec,
            { SpotNear(mouth, kIdolExits[kPlaguemawExit], 1.5f) }, _summons);
        if (out.empty())
        {
            Log("plaguemaw-refused", why);
            return;
        }
        Creature* plaguemaw = out.front();
        _plaguemaw.Add(plaguemaw);
        if (plaguemaw->IsAIEnabled)
            plaguemaw->AI()->Talk(EMOTE_PLAGUEMAW_ARRIVES);
        Talk(SAY_PLAGUEMAW);
        EngageRoom(plaguemaw);
        Log("plaguemaw", Acore::StringFormat("why={} health={} standing={}", why, plaguemaw->GetMaxHealth(),
            _units.CountAlive(me)));
    }

    void SendWalkers()
    {
        uint32 const call = _walkerCalls++;
        std::vector<Creature*> const alive = _plaguemaw.Alive(me);
        if (alive.empty())
            return;
        std::size_t const n = Summon(NPC_PATRON, Tune::kWalkerCount, WaveExit(call), alive.front());
        Log("walkers", Acore::StringFormat("call={} exit={} summoned={}", call + 1, WaveExit(call), n));
    }

    // A wave unit that lost its target (a fresh room, an evade) goes for the nearest room player again.
    void Nudge()
    {
        for (Creature* add : _units.Alive(me))
        {
            auto* ai = add->IsAIEnabled ? dynamic_cast<npc_rfd_idol_wave_rework*>(add->AI()) : nullptr;
            if (!ai || ai->IsWalker() || ai->IsEaten() || add->IsInEvadeMode())
                continue;
            if (!add->IsInCombat() || !add->GetVictim())
                EngageRoom(add);
        }
        for (Creature* plaguemaw : _plaguemaw.Alive(me))
            if (!plaguemaw->IsInEvadeMode() && (!plaguemaw->IsInCombat() || !plaguemaw->GetVictim()))
                EngageRoom(plaguemaw);
    }

    // ---- ID2 Oven Heat ----
    void UpdateHeatClock(char const* why)
    {
        uint32 const want = HeatStacks(_now, _stokes);
        if (want == _heat)
            return;
        _heat = want;
        if (Creature* oven = _oven ? ObjectAccessor::GetCreature(*me, _oven) : nullptr)
            oven->CastSpell(oven, SPELL_OVEN_FLARE, true);
        SyncHeat();
        Log("oven-heat", Acore::StringFormat("why={} stacks={} stokes={} pct-per-tick={:.1f}", why, _heat, _stokes,
            float(_heat) * float(Tune::kHeatHundredths) / 100.f));
    }

    // Every living player in the room carries the clock's stacks (a player back from the dead gets them again). The
    // aura has a finite duration (Tune::kHeatAuraMs) and is never saved: each tick refreshes it on the room's players,
    // so it lapses off anyone who left the room, logged out or outlived the ritual (R-1-A M1).
    void SyncHeat()
    {
        Creature* mouth = Mouth();
        if (!mouth || !_heat)
            return;
        for (Player* player : RoomPlayers(me))
        {
            uint32 const have = DungeonKit::Stacks(player, SPELL_OVEN_HEAT);
            if (have < _heat)
                DungeonKit::AddStacks(player, SPELL_OVEN_HEAT, int32(_heat - have), mouth);
            if (Aura* heat = player->GetAura(SPELL_OVEN_HEAT))
                heat->SetDuration(heat->GetMaxDuration());
        }
    }

    // ---- ID3 Flame Spit ----
    void FlameSpit(char const* why)
    {
        Creature* mouth = Mouth();
        if (!mouth)
            return;
        std::vector<Player*> const targets = PickRoomPlayers(me, Tune::kSpitCount(_heroic));
        float const pct = Tune::kSpitPct(_heroic);
        std::string names;
        for (Player* target : targets)
        {
            Position const at = target->GetPosition();
            MechanicRef ref = Mechanic::Circle(mouth, at, Tune::kSpitRadiusYd, Ms(Tune::kSpitWarnMs));
            ref.Damage(pct).TankDamage(pct).School(SPELL_SCHOOL_FIRE).Spell(SPELL_FLAME_SPIT).Weakened()
                .Within(FloorBounds(SLOT_IDOL)).Tag(SpitTag(_heroic));
            Position burst = at;
            burst.m_positionZ += Tune::kSpitBurstUpYd;
            _spits.push_back({ _now + SpitLaunchDelayMs(mouth->GetExactDist(&burst)), burst });
            _fats.push_back({ _now + Tune::kSpitWarnMs, at });
            names += (names.empty() ? "" : ",") + target->GetName();
        }
        Log("flame-spit", Acore::StringFormat("why={} targets={} pct={:.0f}", why, names.empty() ? "none" : names,
            pct));
    }

    // ---- ID4 The Idol's Breath ----
    void Breath(char const* why)
    {
        Creature* mouth = Mouth();
        std::vector<Player*> const picks = PickRoomPlayers(me, 1);
        if (!mouth || picks.empty())
            return;
        Player* target = picks.front();
        float const facing = Position::NormalizeOrientation(std::atan2(target->GetPositionY() - kIdolMouth.y,
            target->GetPositionX() - kIdolMouth.x));
        Position const apex(kIdolMouth.x, kIdolMouth.y, kChannelPoint.z, facing);
        float const pct = Tune::kBreathPct(_heroic);
        if (mouth->IsAIEnabled)
            mouth->AI()->Talk(EMOTE_BREATH, target);
        mouth->CastSpell(target, SPELL_BREATH_MARK, true);
        MechanicRef ref = Mechanic::Zone(mouth, BossMechanics::Shapes::Cone(apex, Tune::kBreathAngleDeg,
            Tune::kBreathLengthYd), Ms(Tune::kBreathWarnMs));
        ref.Damage(pct).TankDamage(pct).School(SPELL_SCHOOL_FIRE).Spell(SPELL_BREATH).Weakened()
            .Persistent(Ms(Tune::kBreathLingerMs), Ms(0)).ZTolerance(Tune::kBreathZToleranceYd)
            .Within(FloorBounds(SLOT_IDOL)).Tag(BreathTag(_heroic));
        mouth->SetFacingTo(facing);
        _breaths.push_back({ _now + Tune::kBreathWarnMs - Tune::kBreathLookLeadMs, facing });
        Log("breath", Acore::StringFormat("why={} mark={} facing={:.2f} pct={:.0f}", why, target->GetName(), facing,
            pct));
    }

    // Each spit's fireball, the fat after it, and the Breath's look (the controller's own clock).
    void RunPending()
    {
        Creature* mouth = Mouth();
        if (!mouth)
            return;
        for (std::size_t i = 0; i < _spits.size();)
        {
            if (_now < _spits[i].at)
            {
                ++i;
                continue;
            }
            Position const& pos = _spits[i].pos;
            mouth->CastSpell(pos.GetPositionX(), pos.GetPositionY(), pos.GetPositionZ(), SPELL_SPIT_LOOK, true);
            _spits.erase(_spits.begin() + std::ptrdiff_t(i));
        }
        for (std::size_t i = 0; i < _fats.size();)
        {
            if (_now < _fats[i].at)
            {
                ++i;
                continue;
            }
            MechanicRef ref = Mechanic::Circle(mouth, _fats[i].pos, Tune::kSpitRadiusYd, Ms(Tune::kFatWarnMs));
            ref.Persistent(Ms(Tune::kFatMs), Ms(Tune::kFatTickMs)).Damage(Tune::kFatPct).TankDamage(Tune::kFatPct)
                .School(SPELL_SCHOOL_FIRE).Spell(SPELL_SPIT_FAT).Crossable().Within(FloorBounds(SLOT_IDOL))
                .Tag(FatTag(_heroic));
            _fats.erase(_fats.begin() + std::ptrdiff_t(i));
        }
        for (std::size_t i = 0; i < _breaths.size();)
        {
            if (_now < _breaths[i].at)
            {
                ++i;
                continue;
            }
            mouth->SetFacingTo(_breaths[i].facing);
            mouth->CastSpell(mouth, SPELL_BREATH_LOOK, true);
            _breaths.erase(_breaths.begin() + std::ptrdiff_t(i));
        }
    }

    // ---- ID7 the wipe (rule 112) ----
    bool CheckWipe()
    {
        uint32 living = 0;
        for (MapReference const& ref : me->GetMap()->GetPlayers())
            if (Player* player = ref.GetSource(); Hittable(player, me) && InPlayerRoom(player))
                ++living;
        _wipeMs = living ? 0 : _wipeMs + Tune::kTickMs;
        if (!WipeDue(living, _wipeMs))
            return false;
        Wipe("room-empty");
        return true;
    }

    void Wipe(char const* why)
    {
        Log("wipe", Acore::StringFormat("why={} waves={} plaguemaw={} standing={} heat={} stokes={}", why,
            _wavesSent, _plaguemawSent ? 1 : 0, _units.CountAlive(me), _heat, _stokes));
        Talk(SAY_RITUAL_FAILED);
        Finish(false);
        if (InstanceScript* instance = RfdInstance(me))
            instance->SetBossState(SLOT_IDOL, NOT_STARTED);
    }

    // Every unit, shape and aura of the ritual (RB-1: one place). A win leaves Plaguemaw's corpse (his loot).
    void Finish(bool won)
    {
        _running = false;
        if (Creature* mouth = Mouth())
            Mechanic::EndEncounter(mouth);
        _units.DespawnAll(me);
        if (!won)
            _plaguemaw.DespawnAll(me);
        if (Creature* mouth = Mouth())
            mouth->DespawnOrUnsummon();
        if (Creature* oven = _oven ? ObjectAccessor::GetCreature(*me, _oven) : nullptr)
            oven->DespawnOrUnsummon();
        ClearRitualAuras(me->GetMap());
        RitualLook(false);
        _units.Clear();
        _plaguemaw.Clear();
        _summons.clear();
        _fats.clear();
        _spits.clear();
        _breaths.clear();
        _mouth.Clear();
        _oven.Clear();
        _spitAt = _breathAt = kNever;
        _wipeMs = 0;
    }

    // Rule 123: quest 3525 for every player in the map holding it, both difficulties (an event quest: the stock's
    // exploration-or-event flag; a quest Q turns into another kind is completed outright).
    uint32 CreditQuest()
    {
        Quest const* quest = sObjectMgr->GetQuestTemplate(kQuestIdol);
        uint32 n = 0;
        for (MapReference const& ref : me->GetMap()->GetPlayers())
        {
            Player* player = ref.GetSource();
            if (!player || player->GetQuestStatus(kQuestIdol) != QUEST_STATUS_INCOMPLETE)
                continue;
            if (quest && quest->HasSpecialFlag(QUEST_SPECIAL_FLAGS_EXPLORATION_OR_EVENT))
                player->AreaExploredOrEventHappens(kQuestIdol);
            else
                player->CompleteQuest(kQuestIdol);
            ++n;
        }
        return n;
    }

    SummonList _summons;                    // SummonWave's list (the mouth is the summoner)
    RazorfenDownsShared::SummonSet _units;  // every wave unit and walker
    RazorfenDownsShared::SummonSet _plaguemaw;
    std::vector<PendingFat> _fats;
    std::vector<PendingSpit> _spits;
    std::vector<PendingBreath> _breaths;
    ObjectGuid _mouth;
    ObjectGuid _oven;
    uint64 _now = 0;                        // ms since "Begin the ritual": every timer of the event
    uint64 _spitAt = kNever;
    uint64 _breathAt = kNever;
    uint32 _tickMs = 0;
    uint32 _wipeMs = 0;
    uint32 _wavesSent = 0;
    uint32 _heat = 0;
    uint32 _stokes = 0;
    uint32 _walkerCalls = 0;
    bool _plaguemawSent = false;
    bool _heroic = false;
    bool _running = false;
};

// ---------------------------------------------------------------------------------------------------------------------
// Plaguemaw the Rotting (the event's last unit): Devour, Putrid Belch
// ---------------------------------------------------------------------------------------------------------------------

struct boss_plaguemaw_rework : public ScriptedAI
{
    explicit boss_plaguemaw_rework(Creature* creature)
        // RF-1 m1: his guard (the hold, the switch, his leash, the nobody-inside evade) is the wipe check's room,
        // the doorways included, so a group that holds the NW or SW doorway is fought there, never stood off and
        // evaded; the corridors past the doorways stay out.
        : ScriptedAI(creature), _arena(IdolWipeArena(), LeashOptions("plaguemaw")),
          _bars(kLogDungeon, kPlaguemawLogKey)
    {
    }

    void Reset() override
    {
        Cleanup();
        if (me->IsAlive())
            me->SetFullHealth();    // rule 47 (RB-71)
    }

    void JustEngagedWith(Unit* who) override
    {
        ScriptedAI::JustEngagedWith(who);
        Cleanup();
        _fightMs = 0;
        _heroic = IsHeroicMap(me);
        _arena.Engage(me);
        OnBossPull(me, kKey);
        _devourAt = 0;                      // "On arrival"
        _belchAt = Tune::kBelchFirstMs;
    }

    void EnterEvadeMode(EvadeReason why) override
    {
        Cleanup();
        ScriptedAI::EnterEvadeMode(why);
        if (me->IsAlive())
            me->SetFullHealth();    // rule 47 (RB-71)
    }

    void JustDied(Unit* killer) override
    {
        LogFiring(me, kKey, "plaguemaw-death", uint32(_fightMs), Acore::StringFormat("meals={} glutted={} belches={} "
            "killer={}", _meals, _feast.Stacks(), _belches, killer ? killer->GetName() : "none"));
        Cleanup();
        // The controller ends the event (FF F15): it owns slot 4.
        if (InstanceScript* instance = RfdInstance(me))
            if (Creature* controller = instance->GetCreature(kGuidBelnistrasz))
                if (controller->IsAIEnabled)
                    controller->AI()->DoAction(Idol::kActionPlaguemawDied);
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

    void UpdateAI(uint32 diff) override
    {
        RazorfenDownsRework::NoAssist(me);      // rule 29, LESSONS L1: every tick, before UpdateVictim
        if (auto r = _bars.Check(me))           // every tick, before any gate (rule 86)
            OnBarEnded(*r);
        if (!UpdateVictim())
            return;
        _fightMs += diff;
        if (!_arena.Update(me, diff))
            return;     // off the arena, or nobody on it for 10 s: evading
        UpdateFeast(diff);
        if (!_bars.Busy(me) && _fightMs >= _belchAt)
            StartBelch();
        if (_fightMs >= _devourAt && !_feast.Active())
        {
            _devourAt = _fightMs + Tune::kDevourEveryMs;
            Devour();
        }
        if (!_bars.Busy(me))
            DoMeleeAttackIfReady();
    }

private:
    // The registry owner: the mouth that summoned him (a GM's spawn owns its own shapes).
    Unit* Owner()
    {
        if (TempSummon* summon = me->ToTempSummon())
            if (Creature* mouth = ObjectAccessor::GetCreature(*me, summon->GetSummonerGUID()))
                return mouth;
        return me;
    }

    // ---- ID6 Devour (S0's Feast: the meal is pulled in) ----
    void Devour()
    {
        std::list<Creature*> near;
        me->GetCreatureListWithEntryInGrid(near, std::vector<uint32>{ NPC_PATRON, NPC_FLAMECALLER, NPC_CAPTAIN,
            NPC_CHEF }, Tune::kDevourRangeYd);
        std::vector<RazorfenDownsKit::FoodView> foods;
        std::vector<Creature*> units;
        for (Creature* unit : near)
        {
            auto* ai = unit->IsAIEnabled ? dynamic_cast<npc_rfd_idol_wave_rework*>(unit->AI()) : nullptr;
            RazorfenDownsKit::FoodView view;
            view.guid = unit->GetGUID().GetRawValue();
            view.at = DungeonKit::PlaneOf(unit);
            view.z = unit->GetPositionZ();
            view.rank = FoodRank(unit->GetEntry());
            view.valid = ai && !ai->IsEaten() && unit->IsAlive() && unit->IsInWorld()
                && Edible(unit->GetEntry(), _heroic);
            foods.push_back(view);
            units.push_back(unit);
        }
        std::optional<std::size_t> const pick = RazorfenDownsKit::PickFood(foods, DungeonKit::PlaneOf(me),
            Tune::kDevourRangeYd);
        if (!pick)
            return;
        Creature* food = units[*pick];
        auto* ai = dynamic_cast<npc_rfd_idol_wave_rework*>(food->AI());
        ai->BeEaten();
        RazorfenDownsKit::FeastSpec spec;
        spec.tuning.mealMs = Tune::kDevourMealMs;
        spec.tuning.healPct = Tune::kDevourHealPct;
        spec.tuning.stackCap = Tune::kGluttedCap(_heroic);
        spec.tuning.reachYd = Tune::kDevourReachYd;
        spec.tuning.approachMs = Tune::kDevourPullMs;
        spec.how = RazorfenDownsKit::FeastHow::FoodPulled;
        spec.stackSpell = SPELL_GLUTTED;
        spec.logPrefix = kKey;
        spec.onMeal = [](Creature* boss, Creature* meal)
        {
            // The Chef (heroic only) is a big meal: the Feast gave one stack, the rest come here (no cap on heroic).
            if (uint32 const extra = MealStacks(meal->GetEntry()) - 1)
                DungeonKit::AddStacks(boss, SPELL_GLUTTED, int32(extra), boss);
            DungeonKit::LogMechanic(kLogDungeon, kKey, "devour", Acore::StringFormat("meal={} boss-hp={:.1f} "
                "glutted={}", meal->GetEntry(), boss->GetHealthPct(), DungeonKit::Stacks(boss, SPELL_GLUTTED)));
            meal->DespawnOrUnsummon();
        };
        spec.onFail = [](Creature* boss, ObjectGuid mealGuid)
        {
            if (Creature* meal = ObjectAccessor::GetCreature(*boss, mealGuid); meal && meal->IsAlive())
                if (auto* mealAi = meal->IsAIEnabled ? dynamic_cast<npc_rfd_idol_wave_rework*>(meal->AI()) : nullptr)
                    mealAi->Release();
        };
        if (!_feast.Begin(me, food, spec))
        {
            ai->Release();
            return;
        }
        ++_meals;
        me->CastSpell(food, SPELL_DEVOUR_LOOK, true);
    }

    // A meal killed on its way in is no meal: the Feast stops before it heals.
    void UpdateFeast(uint32 diff)
    {
        if (!_feast.Active())
            return;
        Creature* food = ObjectAccessor::GetCreature(*me, _feast.Food());
        if (food && !food->IsAlive())
        {
            _feast.Stop();
            LogFiring(me, kKey, "devour-denied", uint32(_fightMs), Acore::StringFormat("meal={}", food->GetEntry()));
            return;
        }
        _feast.Update(me, diff);
    }

    // ---- ID6 Putrid Belch: 10 yd on him (the tank steps out too), Putrid Stench the rider ----
    void StartBelch()
    {
        if (_bars.Start(me, nullptr, kBelchBar) != DungeonKit::BarStart::Started)
        {
            _belchAt = _fightMs + DungeonKit::BarLatch::RetryMs(kBelchBar);
            return;
        }
        _belchAt = _fightMs + Tune::kBelchEveryMs;
        float const pct = Tune::kBelchPct(_heroic);
        MechanicRef ref = Mechanic::Circle(Owner(), me, Tune::kBelchRadiusYd, Ms(Tune::kBelchCastMs));
        ref.Damage(pct).TankDamage(pct).School(SPELL_SCHOOL_NATURE).Spell(SPELL_BELCH).Weakened()
            .Rider(SPELL_PUTRID_STENCH).Within(FloorBounds(SLOT_IDOL)).Tag(TAG_BELCH);
        _belchCircle = ref.Handle();
        // P8: the pre-heal mark on everyone the cloud would catch now.
        uint32 marked = 0;
        for (Player* player : RoomPlayers(me))
            if (me->GetExactDist2d(player) <= Tune::kBelchRadiusYd)
            {
                me->CastSpell(player, SPELL_BELCH_MARK, true);
                ++marked;
            }
        ++_belches;
        LogFiring(me, kKey, "belch-start", uint32(_fightMs), Acore::StringFormat("pct={:.0f} marked={}", pct,
            marked));
    }

    void OnBarEnded(DungeonKit::BarResult const& r)
    {
        if (r.tag != BAR_BELCH)
            return;
        if (r.Landed())
        {
            _belchCircle = {};      // the circle resolves on its own clock
            me->CastSpell(me, SPELL_BELCH_BURST, true);
            return;
        }
        if (_belchCircle)
            Mechanic::Cancel(Owner(), _belchCircle);
        _belchCircle = {};
        if (r.retryMs)
            _belchAt = _fightMs + r.retryMs;
    }

    void Cleanup()
    {
        _bars.Cancel(me);
        _bars.Reset();
        if (_feast.Active())
        {
            ObjectGuid const food = _feast.Food();
            _feast.Stop();
            if (Creature* meal = me->IsInWorld() ? ObjectAccessor::GetCreature(*me, food) : nullptr)
                if (auto* ai = meal->IsAlive() && meal->IsAIEnabled
                    ? dynamic_cast<npc_rfd_idol_wave_rework*>(meal->AI()) : nullptr)
                    ai->Release();
        }
        _feast.ResetStacks();
        if (_belchCircle && me->IsInWorld())
            Mechanic::Cancel(Owner(), _belchCircle);
        _belchCircle = {};
        _devourAt = _belchAt = kNever;
        _meals = _belches = 0;
        _arena.Reset();
    }

    DungeonKit::ArenaGuard _arena;
    DungeonKit::BarLatch _bars;
    RazorfenDownsKit::Feast _feast;
    MechanicHandle _belchCircle;
    uint64 _fightMs = 0;                    // ms since the pull: every timer of the fight
    uint64 _devourAt = kNever;
    uint64 _belchAt = kNever;
    uint32 _meals = 0;
    uint32 _belches = 0;
    bool _heroic = false;
};

// ---------------------------------------------------------------------------------------------------------------------
// `.dbtest rfd idol <subcommand>`
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    npc_belnistrasz_rework* FindController(ChatHandler* handler)
    {
        Creature* controller = RazorfenDownsTest::FindBoss(handler, NPC_BELNISTRASZ);
        if (!controller)
            return nullptr;
        auto* ai = controller->IsAIEnabled ? dynamic_cast<npc_belnistrasz_rework*>(controller->AI()) : nullptr;
        if (!ai)
            handler->SendErrorMessage("{}", "Belnistrasz is not running npc_belnistrasz_rework (the ScriptName).");
        return ai;
    }

    bool Fire(ChatHandler* handler, npc_belnistrasz_rework::TestMechanic mechanic, char const* what)
    {
        npc_belnistrasz_rework* ai = FindController(handler);
        if (!ai)
            return false;
        std::string const error = ai->TestFire(mechanic);
        if (!error.empty())
        {
            handler->SendErrorMessage("{}", error);
            return false;
        }
        handler->PSendSysMessage("The Idol: {} ({}).", what, ai->HeroicNumbers() ? "heroic numbers"
            : "normal numbers");
        return true;
    }

    bool HandleInfo(ChatHandler* handler)
    {
        return RazorfenDownsTest::ShowBossInfo(handler, Idol::kPlaguemawEntry, SLOT_IDOL);
    }

    bool HandleState(ChatHandler* handler)
    {
        npc_belnistrasz_rework* ai = FindController(handler);
        if (!ai)
            return false;
        handler->PSendSysMessage("The Idol: {}", ai->TestState());
        return true;
    }

    bool HandleStart(ChatHandler* handler)
    {
        return Fire(handler, npc_belnistrasz_rework::TestMechanic::Start, "the ritual started (no room check)");
    }

    bool HandleWave(ChatHandler* handler)
    {
        return Fire(handler, npc_belnistrasz_rework::TestMechanic::Wave, "the next wave now");
    }

    bool HandleSpit(ChatHandler* handler)
    {
        return Fire(handler, npc_belnistrasz_rework::TestMechanic::Spit, "Flame Spit (5 yd, 2 s)");
    }

    bool HandleBreath(ChatHandler* handler)
    {
        return Fire(handler, npc_belnistrasz_rework::TestMechanic::Breath, "the Idol's Breath (40 yd cone, 2 s)");
    }

    bool HandlePlaguemaw(ChatHandler* handler)
    {
        return Fire(handler, npc_belnistrasz_rework::TestMechanic::Plaguemaw, "Plaguemaw now");
    }

    bool HandleReset(ChatHandler* handler)
    {
        return Fire(handler, npc_belnistrasz_rework::TestMechanic::Reset, "the wipe end (slot 4 NOT_STARTED)");
    }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info",      HandleInfo,      SEC_GAMEMASTER, Console::No },
            { "state",     HandleState,     SEC_GAMEMASTER, Console::No },
            { "start",     HandleStart,     SEC_GAMEMASTER, Console::No },
            { "wave",      HandleWave,      SEC_GAMEMASTER, Console::No },
            { "spit",      HandleSpit,      SEC_GAMEMASTER, Console::No },
            { "breath",    HandleBreath,    SEC_GAMEMASTER, Console::No },
            { "plaguemaw", HandlePlaguemaw, SEC_GAMEMASTER, Console::No },
            { "reset",     HandleReset,     SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_the_idol_rework()
{
    RegisterDungeonReworkCreatureAI(npc_belnistrasz_rework, RazorfenDownsRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(boss_plaguemaw_rework, RazorfenDownsRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_rfd_idol_wave_rework, RazorfenDownsRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_rfd_idol_mouth_rework, RazorfenDownsRework::kInstanceScriptName);
    RazorfenDownsTest::RegisterBoss(kKey, TestCommands());
}
