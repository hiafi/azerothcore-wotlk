/*
 * mod-dungeon-bosses, Molten Core: the drill of the trash pulls (F-1; mod-boss-mechanics MoltenCoreDrill.h
 * `molten-core-pulls`). Drill only, as DrillMoltenCore.cpp: registered in the sim alone, and its creature rows are in a
 * scratch world schema (the build's G1-RUN-PLAN, step 7).
 *
 * It runs the real scripts. The kinds are bound to map 409 where they are registered, so this file takes in
 * TrashKitsA.cpp itself and registers the same classes under names of their own, without the map; the scratch schema
 * gives those names to the real creatures. The pack is Trash.cpp's.
 *
 * Each pull puts one mob of the kind down beside a player and engages it: what it raises stands 2 to 5 yd from him and
 * sees him inside SummonCreature (`seen=` counts those that did: a pull without any is no evidence). The first mob is a
 * plain creature, no summon, since a summon opens no pack. Nobody but the puller of the last two pulls stays dead or
 * hurt: the raid's size is part of what is measured.
 * Mirrored stock code (AGENTS.md credit rule): none.
 */

// Its loader function under another name: the linker has the real one already.
#define AddSC_mcore_trash_kits_a AddSC_mcore_drill_trash_kits_a_unused
#include "TrashKitsA.cpp"
#undef AddSC_mcore_trash_kits_a

#include "DrillMoltenCore.h"
#include "MoltenCoreDrill.h"
#include "ScriptMgr.h"
#include <array>
#include <set>
#include <vector>

namespace
{
    namespace Mc = MoltenCoreDrill::Mc;
    using MoltenCoreDrill::Iterations;
    using MoltenCoreDrill::PostGroupFailure;
    using MoltenCoreDrill::Raid;
    using MoltenCoreDrill::Say;

    // Did this summon start a fight before its pack had added it, inside SummonCreature? That is the path of the bug,
    // so a pull in which none did proves nothing. McTrashPackAI::AddMember tracks it a moment later, and only then
    // sends it in itself: an attack while no encounter has it is its own.
    struct SawFirst
    {
        bool early = false;
    };

    template <class Kind>
    struct Watched : public Kind, public SawFirst
    {
        explicit Watched(Creature* c) : Kind(c) { }

        void AttackStart(Unit* who) override
        {
            BossMechanics::Registry const* reg = BossMechanics::Registry::Get(this->me->GetMap());
            bool const alone = this->me->IsSummon() && !(reg && reg->FindEncounterOfUnit(this->me->GetGUID()));
            Kind::AttackStart(who);
            early = early || (alone && this->me->IsEngaged());
        }
    };

    struct npc_mcore_drill_flame_imp : public Watched<npc_mcore_flame_imp>
    {
        explicit npc_mcore_drill_flame_imp(Creature* c) : Watched(c) { }
    };

    struct npc_mcore_drill_core_hound : public Watched<npc_mcore_core_hound>
    {
        explicit npc_mcore_drill_core_hound(Creature* c) : Watched(c) { }
    };

    struct npc_mcore_drill_firelord : public Watched<npc_mcore_firelord>
    {
        explicit npc_mcore_drill_firelord(Creature* c) : Watched(c) { }
    };

    struct npc_mcore_drill_lava_spawn : public Watched<npc_mcore_lava_spawn>
    {
        explicit npc_mcore_drill_lava_spawn(Creature* c) : Watched(c) { }
    };

    struct npc_mcore_drill_pack_owner : public McTrashPackAI
    {
        explicit npc_mcore_drill_pack_owner(Creature* c) : McTrashPackAI(c) { }
    };

    struct npc_mcore_drill_pulls : public MoltenCoreDrill::DriverAI
    {
        explicit npc_mcore_drill_pulls(Creature* c) : DriverAI(c), _run(s_run++) { }

        void Begin(Creature* boss) override
        {
            Say("pulls", Acore::StringFormat("begin raid={}", Raid(boss).size()));
        }

        void Tick(Creature* boss, uint32 diff) override
        {
            _tickMs += diff;
            if (_tickMs < kPollMs)
                return;
            _tickMs = 0;
            KeepUp(boss);
            if (_open)
            {
                Watch(boss);
                if (Clock() >= Now().atMs + Now().lastsMs)
                    Close(boss);
                return;
            }
            if (_next >= std::size(Mc::kPulls))
            {
                JudgeProof(boss);
                Say("pulls", Acore::StringFormat("end pulls={} size_bad={} packs_bad={} resets={} unseen={}", _done,
                    _sizeBad, _packsBad, _resets, _unseen));
                Over();
                return;
            }
            if (Clock() >= Now().atMs)
                Open(boss);
        }

    private:
        static constexpr uint32 kPollMs = 100;
        static inline uint32 s_run = 0;
        static inline std::array<uint32, std::size(Mc::kPulls)> s_proven{};     // of the sweep, by pull

        Mc::Pull const& Now() const { return Mc::kPulls[_next]; }

        // The puller of these dies at once and has to stay dead: his death is the pull.
        static bool KillsPuller(Mc::PullCase kind)
        {
            return kind == Mc::PullCase::TankHolds || kind == Mc::PullCase::NobodyHolds;
        }

        // The packs hit harder than the sim's healers heal, and the pulls count the living.
        void KeepUp(Creature* boss)
        {
            for (auto const& ref : boss->GetMap()->GetPlayers())
            {
                Player* const p = ref.GetSource();
                if (!p || (_open && KillsPuller(Now().kind) && p->GetGUID() == _puller))
                    continue;
                if (!p->IsAlive())
                    p->ResurrectPlayer(1.f);
                p->SetFullHealth();
            }
        }

        // The players the pack fights, one left out.
        static std::set<ObjectGuid> Fighters(McTrashPackAI const& pack, Player const* without)
        {
            std::set<ObjectGuid> out;
            for (Creature* c : pack.Living())
                for (ThreatReference const* ref : c->GetThreatMgr().GetUnsortedThreatList())
                    if (Unit const* u = ref->GetVictim(); u && u != without && u->IsPlayer() && u->IsAlive())
                        out.insert(u->GetGUID());
            return out;
        }

        // The pack fights the tank and the puller alone: whoever else a raised mob saw, or a pet, is let go. 40 players
        // stand close enough together for that.
        static uint32 LetOthersGo(McTrashPackAI const& pack, Player const* tank, Player const* puller)
        {
            uint32 gone = 0;
            for (Creature* c : pack.Living())
            {
                std::vector<CombatReference*> others;
                for (auto const& [guid, ref] : c->GetCombatManager().GetPvECombatRefs())
                    if (guid != tank->GetGUID() && guid != puller->GetGUID())
                        others.push_back(ref);
                for (CombatReference* const ref : others)
                    ref->EndCombat();
                gone += uint32(others.size());
            }
            return gone;
        }

        // A pull that proves nothing is no pass: each kind with a bar has to prove itself once a sweep.
        void JudgeProof(Creature* boss)
        {
            if (!Mc::LastRun(_run, Iterations()))
                return;
            for (std::size_t i = 0; i < std::size(Mc::kPulls); ++i)
            {
                bool const none = Barred(Mc::kPulls[i].kind) && !s_proven[i];
                Say("pulls", Acore::StringFormat("sweep pull={} proven={}{}", Mc::PullName(Mc::kPulls[i].kind),
                    s_proven[i], none ? " NEVER PROVEN" : ""));
                Fail(boss, none, Mc::TAG_PULL_SIZE, _sizeBad);
            }
        }

        static bool Barred(Mc::PullCase kind) { return kind != Mc::PullCase::NobodyHolds; }

        // The scripts the scratch schema gave the creature, and its open pack.
        static McTrashPackAI* PackOf(Creature* mob)
        {
            McTrashAI* const ai = MoltenCoreKit::TrashAIOf(mob);
            return ai ? ai->Pack() : nullptr;
        }

        // A creature of the world, not of a summoner.
        static Creature* Place(Player* beside, uint32 entry)
        {
            Map* const map = beside->GetMap();
            Position const at = MoltenCoreKit::DrySpot(beside, beside->GetNearPosition(1.f, 0.f));
            Creature* const mob = new Creature();
            if (!mob->Create(map->GenerateLowGuid<HighGuid::Unit>(), map, PHASEMASK_NORMAL, entry, 0,
                at.GetPositionX(), at.GetPositionY(), at.GetPositionZ(), beside->GetOrientation()))
            {
                delete mob;
                return nullptr;
            }
            mob->SetHomePosition(at);
            if (map->AddToMap(mob))
                return mob;
            delete mob;
            return nullptr;
        }

        void Open(Creature* boss)
        {
            Mc::PullCase const kind = Now().kind;
            Player* const tank = boss->GetVictim() ? boss->GetVictim()->ToPlayer() : nullptr;
            // A caster: he may die here, and the sim's member under test is a warrior.
            Player* puller = nullptr;
            for (Player* p : Raid(boss))
                if (!puller && p != tank && p->HasCasterSpec() && !p->HasHealSpec() && !p->HasTankSpec())
                    puller = p;
            uint32 const entry = kind == Mc::PullCase::Imps ? uint32(NPC_FLAME_IMP) : kind == Mc::PullCase::Split
                ? uint32(NPC_FIRELORD) : uint32(NPC_CORE_HOUND);
            Creature* const mob = tank && puller ? Place(puller, entry) : nullptr;
            if (!mob || !MoltenCoreKit::TrashAIOf(mob))
            {
                Say("pulls", Acore::StringFormat("pull={} did not run: tank={} puller={} mob={} script=0",
                    Mc::PullName(kind), tank ? 1 : 0, puller ? 1 : 0, mob ? 1 : 0));
                if (mob)
                    mob->AddObjectToRemoveList();
                Fail(boss, true, Mc::TAG_PULL_SIZE, _sizeBad);      // else the sweep shows no failure at all
                Over();
                return;
            }

            _open = true;
            _mob = mob->GetGUID();
            _puller = puller->GetGUID();
            _owners.clear();
            _encounters.clear();
            _spawns.clear();
            _seen.clear();
            _most = _want = _oneSpawn = 0;
            _home = false;
            _tankAlone = true;
            _raid = uint32(Raid(boss).size());      // counted by the drill, before anybody dies of the pull
            // It may have seen him as it was put down; if not, he pulls it now. The whole pack rises inside this call.
            if (!PackOf(mob))
                mob->EngageWithTarget(kind == Mc::PullCase::Split ? tank : puller);
            McTrashPackAI* const pack = PackOf(mob);
            _held = pack ? pack->Held() : 0;
            _want = kind == Mc::PullCase::Imps ? SwarmSize(_raid) : kind == Mc::PullCase::Split ? 1 : HoundPack(_raid);
            Say("pulls", Acore::StringFormat("pull={} raid={} held={} want={} members={} puller={}", Mc::PullName(kind),
                _raid, _held, _want, pack ? pack->Members().size() : 0, puller->GetName()));

            if (KillsPuller(kind))
            {
                uint32 gone = 0;
                if (pack && kind == Mc::PullCase::TankHolds)
                {
                    pack->Living().back()->EngageWithTarget(tank);
                    gone = LetOthersGo(*pack, tank, puller);
                }
                // With others in the fight too, the pack would stay without being sent on to the tank.
                std::set<ObjectGuid> const fighters = pack ? Fighters(*pack, puller) : std::set<ObjectGuid>();
                _tankAlone = fighters.size() == 1 && fighters.count(tank->GetGUID());
                Say("pulls", Acore::StringFormat("pull={} puller dies: others_in_combat={} tank_alone={} "
                    "let_go={}", Mc::PullName(kind), fighters.size(), _tankAlone ? 1 : 0, gone));
                Unit::Kill(mob, puller);
            }
            Watch(boss);
        }

        void Watch(Creature* boss)
        {
            std::list<Creature*> owners;
            boss->GetCreatureListWithEntryInGrid(owners, MoltenCoreKit::NPC_PACK_OWNER, 150.f);
            // The sim never empties a map's remove list: the owners of the iterations before still lie in the grid.
            for (Creature* c : owners)
                if (McTrashPackAI const* ai = c->IsInWorld() ? dynamic_cast<McTrashPackAI const*>(c->AI()) : nullptr;
                    ai && ai->Open() && !_known.count(c->GetGUID()))
                    _owners.insert(c->GetGUID());
            if (BossMechanics::Registry const* reg = BossMechanics::Registry::Get(boss->GetMap()))
                reg->ForEachEncounter([this, boss](BossMechanics::Encounter const& e)
                {
                    if (e.owner != boss->GetGUID() && !_known.count(e.owner))
                        _encounters.insert(e.owner);
                });

            McTrashPackAI* const pack = PackOf(ObjectAccessor::GetCreature(*boss, _mob));
            if (!pack || (_pack && pack->me->GetGUID() != _pack))
            {
                if (!std::exchange(_home, true))
                    Say("pulls", Acore::StringFormat("pull={} went home at={:.1f}", Mc::PullName(Now().kind),
                        (Clock() - Now().atMs) / 1000.f));
                return;
            }
            _pack = pack->me->GetGUID();
            for (Creature* c : pack->Members())
            {
                if (c->GetEntry() == NPC_LAVA_SPAWN)
                    _spawns.insert(c->GetGUID());
                if (SawFirst const* saw = dynamic_cast<SawFirst const*>(c->AI()); saw && saw->early)
                    _seen.insert(c->GetGUID());
                if (c->GetMaxHealth() < Mc::kPullHealth)
                    DungeonKit::RaidCount::ApplyHealth(c, Mc::kPullHealth);
            }
            _most = std::max(_most, uint32(pack->Members().size() - _spawns.size()));
            if (Clock() < Now().atMs + Mc::kPullOneSpawnMs)
                _oneSpawn = uint32(_spawns.size());
        }

        void Close(Creature* boss)
        {
            Mc::PullCase const kind = Now().kind;
            bool const barred = Barred(kind);
            bool const sizeOk = _held == _raid && _most == _want && (kind != Mc::PullCase::Split
                || (_oneSpawn == 1 && _spawns.size() == Mc::kPullSpawnsEnd));
            bool const packsOk = _owners.size() == 1 && _encounters.size() == 1;
            bool const proves = !_seen.empty() && (kind != Mc::PullCase::TankHolds || _tankAlone);
            if (barred)
            {
                ++_done;
                _unseen += proves ? 0 : 1;
                s_proven[_next] += proves ? 1 : 0;
                Fail(boss, !sizeOk, Mc::TAG_PULL_SIZE, _sizeBad);
                Fail(boss, !packsOk, Mc::TAG_PULL_PACKS, _packsBad);
                Fail(boss, _home, Mc::TAG_PULL_RESET, _resets);
            }
            Say("pulls", Acore::StringFormat("over={} raid={} held={} members={}/{} spawns={}:{} owners={} "
                "encounters={} home={} seen={} evidence={}{}", Mc::PullName(kind), _raid, _held, _most, _want,
                _oneSpawn, _spawns.size(), _owners.size(), _encounters.size(), _home ? 1 : 0, _seen.size(),
                proves ? 1 : 0, !barred ? " (no bar)" : !sizeOk || !packsOk || _home ? " BAD"
                : proves ? " ok" : " UNPROVEN"));

            // A pack that went home may have been pulled again by its first mob.
            Creature* const mob = ObjectAccessor::GetCreature(*boss, _mob);
            if (McTrashPackAI* const pack = PackOf(mob))
                pack->Evade("drill-over");
            if (mob)
                mob->AddObjectToRemoveList();
            if (Player* const p = ObjectAccessor::GetPlayer(*boss, _puller); p && !p->IsAlive())
                p->ResurrectPlayer(1.f);
            _known.insert(_owners.begin(), _owners.end());
            _known.insert(_encounters.begin(), _encounters.end());
            _pack.Clear();
            _open = false;
            ++_next;
        }

        static void Fail(Creature* boss, bool bad, uint32 tag, uint32& count)
        {
            if (!bad)
                return;
            ++count;
            PostGroupFailure(boss, tag);
        }

        std::set<ObjectGuid> _known;        // the owners of the pulls before
        std::set<ObjectGuid> _owners;
        std::set<ObjectGuid> _encounters;
        std::set<ObjectGuid> _spawns;
        std::set<ObjectGuid> _seen;         // raised mobs that started a fight before their pack had added them
        ObjectGuid _mob;
        ObjectGuid _puller;
        ObjectGuid _pack;
        std::size_t _next = 0;
        uint32 _tickMs = 0;
        uint32 _most = 0;                   // members seen at once, the Lava Spawns left out
        uint32 _want = 0;                   // asked for by the drill's own count of the raid
        uint32 _raid = 0;
        uint32 _held = 0;                   // the pack's count
        uint32 _oneSpawn = 0;
        uint32 _done = 0;
        uint32 _sizeBad = 0;
        uint32 _packsBad = 0;
        uint32 _resets = 0;
        uint32 _unseen = 0;                 // pulls with a bar that proved nothing
        uint32 _run;
        bool _tankAlone = true;
        bool _open = false;
        bool _home = false;
    };
}

void MoltenCoreDrill::RegisterTrashDrills()
{
    RegisterCreatureAI(npc_mcore_drill_flame_imp);
    RegisterCreatureAI(npc_mcore_drill_core_hound);
    RegisterCreatureAI(npc_mcore_drill_firelord);
    RegisterCreatureAI(npc_mcore_drill_lava_spawn);
    RegisterCreatureAI(npc_mcore_drill_pack_owner);
    RegisterCreatureAI(npc_mcore_drill_pulls);
}
