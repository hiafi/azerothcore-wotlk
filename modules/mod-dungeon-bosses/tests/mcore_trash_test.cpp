// Host tests for TrashLogic.h (WP KT-MC): the pack table, a pull's health, who opens a pack and when, when a mob takes
// the others' enemy, when a pack is over. The engine half cannot run here: the order it depends on is pinned in the
// source of Trash.cpp, TrashKitsA.cpp and the core's Object.cpp.
#include "../src/MoltenCore/MoltenCoreRework.h"
#include "../src/MoltenCore/TrashLogic.h"
#include "check.h"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <numeric>
#include <sstream>
#include <string>

using namespace MoltenCoreKit;

namespace
{
    std::uint64_t Sum(std::vector<std::uint32_t> const& v)
    {
        return std::accumulate(v.begin(), v.end(), std::uint64_t(0));
    }

    void TestTable()
    {
        TrashTable t;
        CHECK(t.Size() == 0 && t.PullOf(5) == 0 && t.GuidsOf(1).empty());
        std::vector<TrashRow> const bad = t.Set({ { 1, 100 }, { 1, 101 }, { 33, 102 }, { 0, 103 }, { 34, 104 },
            { 2, 100 }, { 2, 0 } });
        CHECK(bad.size() == 4);                         // pulls 0 and 34, a guid twice, no guid
        CHECK(t.Size() == 3);
        CHECK(t.PullOf(100) == 1 && t.PullOf(102) == 33 && t.PullOf(103) == 0);
        CHECK(t.GuidsOf(1) == (std::vector<std::uint32_t>{ 100, 101 }));
        CHECK(t.GuidsOf(0).empty());
        CHECK(t.Set({ { 4, 7 } }).empty());             // a second Set replaces the table
        CHECK(t.Size() == 1 && t.PullOf(100) == 0);
    }

    // The pull is worth the same whatever its size, and follows the count.
    void TestHealth()
    {
        CHECK(TrashPerPlayer(false) == 45000 && TrashPerPlayer(true) == 56250);
        CHECK(Sum(PackHealth(false, 20, 100, { 1.f })) == 900000);
        CHECK(Sum(PackHealth(false, 20, 100, { 1.f, 1.f, 1.f, 1.f, 1.f, 1.f, 1.f })) == 900000);
        CHECK(Sum(PackHealth(true, 20, 100, { 2.f, 1.f })) == 1125000);
        CHECK(Sum(PackHealth(false, 40, 100, { 2.f, 1.f })) == 1800000);
        CHECK(Sum(PackHealth(false, 3, 100, { 1.f })) == 450000);           // the raid count's floor of 10
        CHECK(Sum(PackHealth(false, 60, 100, { 1.f })) == 1800000);         // ... and its cap of 40
        CHECK(Sum(PackHealth(false, 20, 10, { 1.f, 1.f })) == 90000);       // `health 10`
        CHECK(PackHealth(false, 20, 0, { 1.f })[0] > 0);
    }

    void TestJudge()
    {
        PackMember const dead{ false, false };
        PackMember const idle{ true, false };
        PackMember const fights{ true, true };
        CHECK(JudgePack({ fights, dead }, true) == PackVerdict::Fighting);
        CHECK(JudgePack({ dead, dead }, true) == PackVerdict::Killed);
        CHECK(JudgePack({ dead, dead }, false) == PackVerdict::Killed);
        CHECK(JudgePack({ idle, dead }, true) == PackVerdict::Evade);
        CHECK(JudgePack({ idle, idle }, false) == PackVerdict::Fighting);   // the pull is a moment old
        CHECK(JudgePack({ idle, fights }, true) == PackVerdict::Fighting);
        CHECK(JudgePack({}, true) == PackVerdict::Killed);
    }

    // ---- a raised mob and the player beside it ----

    // Map::SummonCreature as the frame meets it: the new mob's IsSummonedBy, then the relocation notifier (a player in
    // sight pulls it at once), and only then the caller's AddMember. An imp swarm of `stands` is filled up to `wanted`.
    struct SwarmRoom
    {
        static constexpr std::size_t kRunaway = 1000;

        bool joinsFirst = true;         // IsSummonedBy joins the summoner's pack
        bool summonsOpenNone = true;    // JustEngagedWith knows a summon
        bool playerNear = true;
        std::size_t wanted = 40;

        std::size_t raised = 0;
        std::size_t packs = 0;
        std::size_t pulledTwice = 0;    // OnPackPulled ran again on a mob: two sets of timers

        void Engaged(bool inPack, bool summoned, std::size_t stands, std::size_t& pulls)
        {
            if (StepOnEngage(inPack, false, summoned && summonsOpenNone) != EngageStep::OpenPack)
                return;
            ++packs;
            ++pulls;
            FillUp(stands);
        }

        void FillUp(std::size_t stands)
        {
            for (std::size_t i = stands; i < wanted && raised < kRunaway; ++i)
                Raise();
        }

        void Raise()
        {
            ++raised;
            std::size_t pulls = 0;
            if (playerNear)
                Engaged(joinsFirst, true, 1, pulls);
            ++pulls;                    // the leader's own OnPackPulled on it
            pulledTwice += pulls > 1 ? 1 : 0;
        }

        void Pull(std::size_t stands)
        {
            std::size_t pulls = 0;
            Engaged(false, false, stands, pulls);
        }
    };

    void TestRaisedMobs()
    {
        CHECK(StepOnEngage(false, false, false) == EngageStep::OpenPack);
        CHECK(StepOnEngage(true, false, false) == EngageStep::Fight);
        CHECK(StepOnEngage(false, true, false) == EngageStep::Fight);       // it is opening one: no second
        CHECK(StepOnEngage(true, false, true) == EngageStep::Fight);
        CHECK(StepOnEngage(false, false, true) == EngageStep::Alone);

        // Ten imps to 20 and to 40, five hounds to 8, a player in the swarm or not: one pack, the wanted number.
        struct Size { std::size_t stands; std::size_t wanted; };
        for (Size const size : { Size{ 10, 20 }, Size{ 10, 40 }, Size{ 5, 8 } })
            for (bool const near : { false, true })
            {
                SwarmRoom room;
                room.wanted = size.wanted;
                room.playerNear = near;
                room.Pull(size.stands);
                CHECK(room.packs == 1 && room.raised == size.wanted - size.stands && room.pulledTwice == 0);
            }

        // Joined only after SummonCreature it never stops (B-1); each of the two guards alone holds it.
        SwarmRoom late;
        late.joinsFirst = false;
        late.summonsOpenNone = false;
        late.Pull(10);
        CHECK(late.raised >= SwarmRoom::kRunaway && late.packs > 1);
        SwarmRoom joined;
        joined.summonsOpenNone = false;
        joined.Pull(10);
        CHECK(joined.packs == 1 && joined.raised == 30);
        SwarmRoom guarded;
        guarded.joinsFirst = false;
        guarded.Pull(10);
        CHECK(guarded.packs == 1 && guarded.raised == 30 && guarded.pulledTwice == 0);
    }

    // ---- a mob that lost its enemy ----

    struct Foe
    {
        bool alive = true;
        bool seen = true;               // false: vanished, feigned, left
        bool Fights() const { return alive && seen; }
    };

    // A pack's ticks: every mob picks from its list, or asks the others, or sends the pack home.
    struct PackRoom
    {
        struct Mob
        {
            std::vector<std::size_t> list;
            std::size_t victim = 0;     // the last it swung at: stays after a vanish, not after a death
            bool charmed = false;
        };

        std::vector<Foe> foes;
        std::vector<Mob> mobs;
        bool stale = false;             // hand on the last victim, unasked

        bool HasTarget(Mob const& m) const
        {
            if (stale)
                return foes[m.victim].alive;
            return std::any_of(m.list.begin(), m.list.end(), [this](std::size_t f) { return foes[f].Fights(); });
        }

        // False: the pack went home.
        bool Tick()
        {
            for (Mob& m : mobs)
            {
                if (m.charmed)
                    continue;
                auto const own = std::find_if(m.list.begin(), m.list.end(),
                    [this](std::size_t f) { return foes[f].Fights(); });
                if (own != m.list.end())
                {
                    m.victim = *own;
                    continue;
                }
                bool relinked = false;
                for (Mob const& c : mobs)
                    if (&c != &m && HandsOn(true, c.charmed, HasTarget(c)))
                    {
                        for (std::size_t const f : c.list)
                            if ((stale || foes[f].Fights()) && std::find(m.list.begin(), m.list.end(), f)
                                == m.list.end())
                                m.list.push_back(f);
                        relinked = true;
                        break;
                    }
                if (!relinked || !AsksTheOthers(EvadeKind::Other))
                    return false;
            }
            return true;
        }

        std::size_t TicksToGoHome(std::size_t limit)
        {
            for (std::size_t i = 1; i <= limit; ++i)
                if (!Tick())
                    return i;
            return 0;
        }
    };

    void TestLostEnemy()
    {
        CHECK(AsksTheOthers(EvadeKind::NoHostiles) && AsksTheOthers(EvadeKind::Other));
        CHECK(!AsksTheOthers(EvadeKind::Boundary) && !AsksTheOthers(EvadeKind::SequenceBreak)
            && !AsksTheOthers(EvadeKind::NoPath));
        CHECK(HandsOn(true, false, true));
        CHECK(!HandsOn(false, false, true) && !HandsOn(true, true, true) && !HandsOn(true, false, false));

        // The puller (0) dies; the tank (1) holds one mob, the other two know the puller alone. The pack fights on.
        PackRoom room;
        room.foes = { {}, {} };
        room.mobs = { { { 0, 1 }, 1 }, { { 0 }, 0 }, { { 0 }, 0 } };
        CHECK(room.TicksToGoHome(5) == 0);
        room.foes[0].alive = false;
        CHECK(room.TicksToGoHome(5) == 0);
        for (PackRoom::Mob const& m : room.mobs)
            CHECK(m.victim == 1);
        // Then the tank too: home in the same tick.
        room.foes[1].alive = false;
        CHECK(room.TicksToGoHome(5) == 1);

        // The last one alive vanishes, feigns death or leaves: home at once. Handing on the last victim, unasked, the
        // mobs would keep each other in the fight for good.
        for (bool const stale : { false, true })
        {
            PackRoom gone;
            gone.stale = stale;
            gone.foes = { { true, false } };
            gone.mobs = { { { 0 }, 0 }, { { 0 }, 0 } };
            CHECK(gone.TicksToGoHome(200) == (stale ? 0u : 1u));
        }

        // Everyone gone but a charmed mob, which fights its own pack: home.
        PackRoom charm;
        charm.foes = { { false, true }, {} };
        charm.mobs = { { { 0 }, 0 }, { { 1 }, 1, true } };
        CHECK(charm.TicksToGoHome(5) == 1);
    }

    void TestAbsent()
    {
        AbsentSpawn const corpse{ false, false, true };
        AbsentSpawn const unloaded{ false, false, false };
        AbsentSpawn const up{ true, false, false };
        AbsentSpawn const elsewhere{ true, true, false };
        CHECK(JudgeAbsent(corpse, true) == AbsentFate::StayDown && JudgeAbsent(corpse, false) == AbsentFate::StandUp);
        CHECK(JudgeAbsent(unloaded, true) == AbsentFate::StayDown);
        CHECK(JudgeAbsent(unloaded, false) == AbsentFate::Leave);
        CHECK(JudgeAbsent(up, true) == AbsentFate::TakeAway && JudgeAbsent(up, false) == AbsentFate::Leave);
        CHECK(JudgeAbsent(elsewhere, true) == AbsentFate::Leave && JudgeAbsent(elsewhere, false) == AbsentFate::Leave);
    }

    void TestThrown()
    {
        CHECK(!ThrownInTheAir(false, false, 0.f) && !ThrownInTheAir(false, false, -12.5f));    // landed
        CHECK(!ThrownInTheAir(false, true, -7.955f) && !ThrownInTheAir(false, true, 0.f));     // a jump, a step down
        CHECK(ThrownInTheAir(false, true, -12.5f) && ThrownInTheAir(false, true, 12.5f));      // 225882 and 225963
        CHECK(ThrownInTheAir(true, false, 0.f));                                               // a bot's knock
    }

    // ---- the engine half, by its source ----

    std::string ReadSource(std::filesystem::path const& below)
    {
        std::ifstream in(std::filesystem::path(__FILE__).parent_path().parent_path() / below);
        std::stringstream text;
        text << in.rdbuf();
        return text.str();
    }

    // The body of the function that starts at `head`, to the first closing brace on its own indent.
    std::string Body(std::string const& text, std::string const& head, std::string const& indent)
    {
        std::size_t const from = text.find(head);
        if (from == std::string::npos)
            return {};
        return text.substr(from, text.find("\n" + indent + "}\n", from) - from);
    }

    bool InOrder(std::string const& text, std::vector<std::string> const& parts)
    {
        std::size_t at = 0;
        for (std::string const& part : parts)
        {
            at = text.find(part, at);
            if (at == std::string::npos)
                return false;
            at += part.size();
        }
        return true;
    }

    void TestSource()
    {
        std::string const frame = ReadSource("src/MoltenCore/Trash.cpp");
        CHECK(InOrder(Body(frame, "void McTrashAI::IsSummonedBy(", "    "), { "->Pack()", "pack->Adopt(me);" }));
        CHECK(InOrder(Body(frame, "void McTrashAI::JustEngagedWith(", "    "),
            { "StepOnEngage(Pack() != nullptr, _joining, me->IsSummon())", "!= EngageStep::OpenPack", "return;",
            "SummonCreature(NPC_PACK_OWNER" }));
        CHECK(InOrder(Body(frame, "bool McTrashPackAI::Adopt(", "    "), { "!_open", "ai->Join(me->GetGUID());" }));
        CHECK(InOrder(Body(frame, "void McTrashPackAI::AddMember(", "    "), { "if (!Adopt(add))", "Relink(add);" }));

        std::string const evade = Body(frame, "void McTrashAI::EnterEvadeMode(", "    ");
        CHECK(InOrder(evade, { "AsksTheOthers(EvadeKind(why))", "pack->Relink(me)", "pack->Evade(" }));
        std::string const relink = Body(frame, "bool McTrashPackAI::Relink(", "    ");
        CHECK(InOrder(relink, { "GetThreatMgr().GetCurrentVictim()", "HandsOn(", "EngageWithTarget(victim)" }));
        CHECK(relink.find("c->GetVictim()") == std::string::npos);
        // The pack is closed before its own evades, or they would ask it again.
        CHECK(InOrder(Body(frame, "void McTrashPackAI::End(", "    "), { "_open = false;", "EnterEvadeMode(" }));

        // The core's side of it: IsSummonedBy (InitSummon) comes before the new creature looks around.
        std::string const summon = Body(ReadSource("../../src/server/game/Entities/Object/Object.cpp"),
            "TempSummon* Map::SummonCreature(", "");
        CHECK(InOrder(summon, { "AddToMap(summon", "summon->InitSummon();", "AIRelocationNotifier notifier(*summon" }));
        CHECK(Body(ReadSource("../../src/server/game/Entities/Creature/TemporarySummon.cpp"),
            "void TempSummon::InitSummon(", "").find("AI()->IsSummonedBy(owner);") != std::string::npos);
        // ... and SelectVictim's evade carries no reason, which is EVADE_REASON_OTHER.
        CHECK(Body(ReadSource("../../src/server/game/Entities/Unit/Unit.cpp"), "Unit* Creature::SelectVictim(", "")
            .find("AI()->EnterEvadeMode();") != std::string::npos);
        CHECK(ReadSource("../../src/server/game/AI/CreatureAI.h").find(
            "EnterEvadeMode(EvadeReason why = EVADE_REASON_OTHER)") != std::string::npos);

        // Every mob the kits raise goes through Raise, and the ones that fill a pack up carry no gold.
        std::string const kitA = ReadSource("src/MoltenCore/TrashKitsA.cpp");
        CHECK(InOrder(Body(kitA, "Creature* Raise(", "        "),
            { "me->SummonCreature(entry", "pack->AddMember(add" }));
        CHECK(InOrder(Body(kitA, "void FillUp(", "        "), { "->Raise(", "add->SetLootMode(0);", "all.push_back" }));
    }
}

int main()
{
    TestTable();
    TestHealth();
    TestJudge();
    TestRaisedMobs();
    TestLostEnemy();
    TestAbsent();
    TestThrown();
    TestSource();
    return Report("mcore_trash_test");
}
