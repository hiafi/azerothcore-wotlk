/*
 * mod-dungeon-bosses, Molten Core: the scripted trash frame (WP KT-MC; HANDOFF 3.13). T0 hands over the pack table, T1
 * and T2 write the twelve kinds on McTrashAI; everything a pack shares is here.
 *
 *   the pull      whoever is pulled first summons the pack's owner, an invisible stalker, and brings every member of
 *                 its pull in on the same player, whatever the distance. Nobody else is called (NoAssist).
 *   the owner     holds the BM encounter, one descriptor (every kind present, once a kind), the brand director and
 *                 every shape: a dead mob takes none of the others' shapes with it. It stands in the middle of the
 *                 living members, so bots read the pack they fight. Register every shape under ShapeOwner(); a frontal
 *                 names the mob as its source.
 *   the count     read once at the pull; 45,000 health per player for the pull (56,250 heroic), split by weight
 *   the end       all down: killed, no respawn while the instance is saved. Nobody fights any more, or one member
 *                 evades (not one that only lost its last enemy: it takes the others'): the whole pack goes home and
 *                 its dead stand up again. On both ends the owner despawns, and its encounter, its shapes, its
 *                 summons, the brands and the pack's auras go with it.
 *   a summon      of a member is in the pack before it can aggro (IsSummonedBy: the engine calls it before the new
 *                 creature looks around), and a summon never opens a pack of its own
 *
 *     struct npc_mcore_molten_giant : public MoltenCoreKit::McTrashAI
 *     {
 *         explicit npc_mcore_molten_giant(Creature* c) : McTrashAI(c) { }
 *         float HealthWeight() const override { return 1.5f; }
 *         void DescribeKind(BossMechanics::Descriptor& d) const override { d.targets.emplace_back(...); }
 *         void OnPackPulled(Unit* who) override { events.ScheduleEvent(EVENT_FISTS, 6s); }
 *         void UpdateKind(uint32 diff) override { events.Update(diff); ...; DoMeleeAttackIfReady(); }
 *         void OnPackEnded(bool killed) override { ... }      // this mob's own state; shapes go by themselves
 *     };
 *     void AddSC_mcore_trash_kits_a() { RegisterDungeonReworkCreatureAI(npc_mcore_molten_giant, kInstanceScriptName); }
 *
 * T0, once from an AddSC_ function: `MoltenCoreKit::SetTrashPacks(kTrashPacks);`
 */

#ifndef MOD_DUNGEON_BOSSES_MOLTEN_CORE_TRASH_H
#define MOD_DUNGEON_BOSSES_MOLTEN_CORE_TRASH_H

#include "Brands.h"
#include "EventMap.h"
#include "MoltenCoreKit.h"
#include "ScriptedCreature.h"
#include "TrashLogic.h"
#include <functional>
#include <vector>

class Creature;
class Player;
class Unit;
class WorldObject;

namespace MoltenCoreKit
{
    // The generated pack table (T0). Call at load; a bad row is logged and left out.
    void SetTrashPacks(std::vector<TrashRow> const& rows);
    TrashTable const& TrashPacks();

    class McTrashAI;

    // The pack's owner (npc_mcore_pack_owner, on NPC_PACK_OWNER).
    class McTrashPackAI : public ScriptedAI
    {
    public:
        static constexpr uint32 kPollMs = 500;
        static constexpr uint32 kGraceMs = 3000;        // before "nobody fights" counts

        explicit McTrashPackAI(Creature* creature);
        ~McTrashPackAI() override;

        // ---- the fight ----
        uint32 Pull() const { return _pull; }                   // 1 to 33; 0: a mob outside the table
        uint32 Held() const { return _count.Held(); }           // the raid count of the pull
        uint32 Targets(uint32 perK) const { return _count.Targets(perK); }
        bool Heroic() const { return _heroic; }
        uint32 FightMs() const { return _fightMs; }
        bool Open() const { return _open; }
        BrandDirector& Brands() { return _brands; }
        // The members, dead ones too. `kind` 0: all.
        std::vector<Creature*> Members(uint32 kind = 0) const;
        std::vector<Creature*> Living(uint32 kind = 0) const;
        // `add` is a member from now on, once; false when the pack is over. The base does it for every summon of a
        // member.
        bool Adopt(Creature* add);
        // An add of a member, set up: health per player x the count (0: untouched), tracked, in combat, gone at the
        // end. `counts`: the pack is not dead before it is.
        void AddMember(Creature* add, uint32 healthPerPlayer = 0, bool counts = true);
        // Auras taken off every player when the pack is over.
        void StripAtEnd(uint32 aura) { _strip.push_back(aura); }

        // ---- the frame's own (McTrashAI, the pull) ----
        void Begin(Creature* first, Unit* who);
        void MemberDied(Creature* member);
        bool Relink(Creature* member);
        void Evade(char const* why);
        // The members of one pull that stand on `on`'s map now.
        static std::vector<Creature*> FindMembers(Creature* on, uint32 pull);

        void Reset() override { }
        void AttackStart(Unit* /*who*/) override { }
        void MoveInLineOfSight(Unit* /*who*/) override { }
        void EnterEvadeMode(EvadeReason /*why*/) override { }
        void UpdateAI(uint32 diff) override;

    private:
        struct Member
        {
            ObjectGuid guid;
            uint32 spawn = 0;
            bool counts = true;
            bool summoned = false;
        };

        void End(bool killed, char const* why);
        void EndAbsent(bool killed, std::vector<Member> const& members);
        void Center();
        std::vector<uint32> MarkAuras() const;

        std::vector<Member> _members;
        std::vector<uint32> _strip;
        BrandDirector _brands;
        DungeonKit::RaidCount::Hold _count;
        uint32 _pull = 0;
        uint32 _scalePct = 100;
        uint32 _fightMs = 0;
        uint32 _pollMs = 0;
        bool _heroic = false;
        bool _open = false;
    };

    // The base of the twelve kinds.
    class McTrashAI : public ScriptedAI
    {
    public:
        explicit McTrashAI(Creature* creature);

        // The pack this mob fights in (null out of a pull).
        McTrashPackAI* Pack() const;
        // The unit that owns every shape: the pack's stalker; the mob itself when there is none (never in a pull).
        Creature* ShapeOwner() const;

        // ---- a kind's hooks ----
        // Its share of the pull's health.
        virtual float HealthWeight() const { return 1.f; }
        // Its rows of the pack's descriptor; asked once a kind.
        virtual void DescribeKind(BossMechanics::Descriptor& /*d*/) const { }
        // Marks of its own that a brand should not land on.
        virtual std::vector<uint32> MarkAuras() const { return {}; }
        // Down but not dead (a Core Hound's body): it no longer counts as up.
        virtual bool IsBody() const { return false; }
        // After every member is in, the health set and the encounter described.
        virtual void OnPackPulled(Unit* /*who*/) { }
        // Every tick in the fight. The default swings.
        virtual void UpdateKind(uint32 /*diff*/) { DoMeleeAttackIfReady(); }
        virtual void OnMemberDied(Creature* /*member*/) { }
        // Its own death, the pack still open.
        virtual void OnKindDied(Unit* /*killer*/) { }
        // Once a pull, on every living or dead member the map still has: its own timers and units.
        virtual void OnPackEnded(bool /*killed*/) { }

        // ---- the frame's order: a kind uses the hooks above ----
        void Reset() final;
        void IsSummonedBy(WorldObject* summoner) final;
        void JustEngagedWith(Unit* who) final;
        void EnterEvadeMode(EvadeReason why = EVADE_REASON_OTHER) final;
        void JustDied(Unit* killer) final;
        void UpdateAI(uint32 diff) final;
        // Nobody stands up again while its pack still fights.
        bool CanRespawn() override { return !Pack(); }

    protected:
        // A pick among the players it fights, `maxRange` yd at most: in its sight, nobody a knock carries.
        DungeonKit::PickRule FightRule(float maxRange) const;
        // The living players in combat within `yd`: who a hit on "everyone" takes.
        std::vector<Player*> Fighters(float yd) const;

        EventMap events;                        // empty at every pull, cleared at its end

    private:
        friend class McTrashPackAI;
        void Join(ObjectGuid pack) { _pack = pack; }

        ObjectGuid _pack;
        bool _joining = false;
    };

    McTrashAI* TrashAIOf(Creature* c);
    // In the air by a knock, not by a jump of his own.
    bool IsThrown(Player const* player);
}

// npc_mcore_pack_owner and `.dbtest mc trash <pull>` (called by AddSC_mcore_kit: no loader line of its own).
void AddSC_mcore_trash_frame();

#endif
