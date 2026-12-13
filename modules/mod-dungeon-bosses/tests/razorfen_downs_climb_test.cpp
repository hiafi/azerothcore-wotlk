// Host tests for Razorfen Downs' climb (KT-RFD, F66 and F67; The Long Cold's Cast Down and Deepening Cold):
// RazorfenDownsKit::ClimbTracker (the warning, the landing, a stack every 5 s from 5 s after landing, the arrival
// clearing a climber, the owner back in reach on the first arrival within 15 yd, the end, the safety) and pins on the
// engine file (the guard paused at the cast-down and resumed at the end and on Stop, stacks cleared on every way out).
#include "RazorfenDownsClimbLogic.h"
#include "check.h"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

using namespace RazorfenDownsKit;

namespace
{
    std::string ReadFile(std::filesystem::path const& path)
    {
        std::ifstream in(path);
        std::stringstream text;
        text << in.rdbuf();
        return text.str();
    }

    std::filesystem::path RfdDir()
    {
        return std::filesystem::path(__FILE__).parent_path().parent_path() / "src" / "RazorfenDowns";
    }

    bool Has(std::vector<std::uint64_t> const& v, std::uint64_t g)
    {
        return std::find(v.begin(), v.end(), g) != v.end();
    }

    std::vector<ClimberView> All(std::vector<std::uint64_t> const& guids)
    {
        std::vector<ClimberView> out;
        for (std::uint64_t g : guids)
            out.push_back({ g, true, false });
        return out;
    }

    void TestWarningAndLanding()
    {
        ClimbTracker t;
        CHECK(!t.Active() && t.Phase() == ClimbPhase::Idle);
        CHECK(t.Begin({}));
        CHECK(!t.Begin({}));                        // refused while running
        CHECK(t.Phase() == ClimbPhase::Warning && !t.OutOfReach());
        ClimbReport r = t.Update(1999, {}, false);
        CHECK(!r.castDown);
        r = t.Update(1, {}, false);
        CHECK(r.castDown && !r.ended);              // 2 s after the yell
        t.Land({ 1, 2, 3 });
        CHECK(t.Phase() == ClimbPhase::Climbing && t.OutOfReach());
        CHECK(t.Climbing().size() == 3 && t.Landed().size() == 3);
    }

    void TestStacks()
    {
        ClimbTracker t;
        t.Begin({});
        t.Update(2000, {}, false);
        t.Land({ 1, 2 });
        std::vector<ClimberView> const view = All({ 1, 2 });
        ClimbReport r = t.Update(4999, view, false);
        CHECK(r.stack.empty());                     // none before 5 s
        r = t.Update(1, view, false);
        CHECK(r.stack.size() == 2 && t.Stacks(1) == 1 && t.Stacks(2) == 1);
        for (int i = 0; i < 5; ++i)
            t.Update(1000, view, false);
        CHECK(t.Stacks(1) == 2);                    // 10 s: the second
        // a long tick adds every stack it covers (no cap)
        r = t.Update(20000, view, false);
        CHECK(r.stack.size() == 8 && t.Stacks(1) == 6);
        CHECK(t.Stacks(99) == 0);
    }

    void TestArrivalResumeAndEnd()
    {
        ClimbTracker t;
        ClimbTuning tuning;
        t.Begin(tuning);
        t.Update(2000, {}, false);
        t.Land({ 1, 2, 3 });
        t.Update(6000, All({ 1, 2, 3 }), false);    // one stack each

        // 1 reaches the summit and stands within 15 yd: cleared, and the owner resumes (once)
        std::vector<ClimberView> view = All({ 1, 2, 3 });
        view[0].arrived = true;
        ClimbReport r = t.Update(100, view, true);
        CHECK(Has(r.arrived, 1) && r.arrived.size() == 1);
        CHECK(r.resumed && !t.OutOfReach() && !r.ended);
        CHECK(t.Climbing().size() == 2 && t.ArrivedCount() == 1);
        // the arrived climber gets no more stacks; the others do
        r = t.Update(5000, All({ 2, 3 }), true);
        CHECK(!Has(r.stack, 1) && Has(r.stack, 2) && Has(r.stack, 3));
        CHECK(!r.resumed);                          // resumes once per climb
        // 2 dies on the ramp: dropped (its stacks to clear)
        view = All({ 2, 3 });
        view[0].present = false;
        r = t.Update(100, view, true);
        CHECK(Has(r.dropped, 2) && !r.ended);
        // a climber missing from the view counts as gone too; 3 arrives: the climb ends
        view = All({ 3 });
        view[0].arrived = true;
        r = t.Update(100, view, true);
        CHECK(Has(r.arrived, 3) && r.ended && !r.timedOut);
        CHECK(!t.Active() && t.Phase() == ClimbPhase::Idle);
        CHECK(t.ArrivedCount() == 2);
        // after the end: nothing
        r = t.Update(100000, view, true);
        CHECK(r.stack.empty() && !r.ended && !r.castDown);
    }

    void TestOutOfReachHoldsUntilSomeoneIsClose()
    {
        // arriving at the summit region is not the same as being within 15 yd of him: he resumes on the reach test
        ClimbTracker t;
        t.Begin({});
        t.Update(2000, {}, false);
        t.Land({ 1, 2 });
        std::vector<ClimberView> view = All({ 1, 2 });
        view[0].arrived = true;
        ClimbReport r = t.Update(100, view, false);
        CHECK(Has(r.arrived, 1) && !r.resumed && t.OutOfReach());
        r = t.Update(100, All({ 2 }), true);
        CHECK(r.resumed && !t.OutOfReach());
    }

    void TestSafetyAndEmpty()
    {
        ClimbTracker t;
        ClimbTuning tuning;
        tuning.maxMs = 60000;
        t.Begin(tuning);
        t.Update(2000, {}, false);
        t.Land({ 1 });
        ClimbReport r = t.Update(59999, All({ 1 }), false);
        CHECK(!r.ended);
        r = t.Update(1, All({ 1 }), false);
        CHECK(r.ended && r.timedOut && r.resumed);  // the safety brings him back too
        CHECK(!t.Active());

        // nobody landed (everyone was dead or a GM): it ends at the first tick and he resumes
        ClimbTracker e;
        e.Begin({});
        e.Update(2000, {}, false);
        e.Land({});
        r = e.Update(1, {}, false);
        CHECK(r.ended && !r.timedOut && r.resumed);

        // Reset (every exit) stops everything
        ClimbTracker s;
        s.Begin({});
        s.Update(2000, {}, false);
        s.Land({ 1 });
        s.Reset();
        CHECK(!s.Active() && !s.OutOfReach() && s.Landed().empty());
        CHECK(s.Begin({}));                         // and a new climb may start
    }

    void TestSpecNumbers()
    {
        // The Long Cold (S:921-931): 2 s after the yell, the first stack 5 s after landing, then every 5 s, 15 yd.
        ClimbTuning const d;
        CHECK(d.warnMs == 2000 && d.firstStackMs == 5000 && d.stackEveryMs == 5000 && d.reachYd == 15.f);
        CHECK(d.maxMs == 0);
        // a clean first climb (about 21 s): 4 stacks by the summit
        ClimbTracker t;
        t.Begin(d);
        t.Update(2000, {}, false);
        t.Land({ 7 });
        t.Update(21000, All({ 7 }), false);
        CHECK(t.Stacks(7) == 4);
    }

    // User #56 C contract (F-1e2): the resume comes once, at the first arrival; the end comes exactly once, after it
    // (in the same report at the latest), and Active() holds until that report.
    void TestResumeThenEndOnce()
    {
        ClimbTracker t;
        t.Begin({});
        t.Update(2000, {}, false);
        t.Land({ 1, 2 });
        int resumes = 0;
        int ends = 0;
        bool endBeforeResume = false;
        std::vector<ClimberView> view = All({ 1, 2 });
        view[0].arrived = true;
        for (int tick = 0; tick < 400; ++tick)
        {
            if (tick == 100)
                view = All({ 2 });                  // 1 arrived; 2 still climbs
            if (tick == 300)
                view[0].arrived = true;             // 2 arrives
            bool const activeBefore = t.Active();
            ClimbReport const r = t.Update(250, view, tick >= 2);
            if (r.resumed)
                ++resumes;
            if (r.ended)
            {
                ++ends;
                endBeforeResume = resumes == 0;
                CHECK(activeBefore && !t.Active());
            }
            else if (ends == 0)
                CHECK(t.Active());                  // never idle before the end
        }
        CHECK(resumes == 1 && ends == 1 && !endBeforeResume);

        // the safety: resume and end in the same report, once
        ClimbTuning tuning;
        tuning.maxMs = 1000;
        ClimbTracker s;
        s.Begin(tuning);
        s.Update(2000, {}, false);
        s.Land({ 1 });
        ClimbReport const r = s.Update(1000, All({ 1 }), false);
        CHECK(r.resumed && r.ended && r.timedOut);
        CHECK(!s.Update(1000, All({ 1 }), false).ended);
    }

    // D6H request 2: a player in the air at the cast-down waits until it is down, at most airborneRetryMs.
    void TestCastDownQueue()
    {
        CHECK(ClimbTuning{}.airborneRetryMs == 1500);
        CastDownQueue q;
        q.Start({ 1, 2, 3 }, 1500);
        std::vector<std::uint64_t> due = q.Due(0, { 2, 3 });
        CHECK(due.size() == 1 && Has(due, 1));      // on the ground: at once
        CHECK(q.Waiting(2) && q.Waiting(3) && !q.Waiting(1));
        due = q.Due(500, { 2, 3 });
        CHECK(due.empty());                         // still in the air
        due = q.Due(250, { 3 });
        CHECK(due.size() == 1 && Has(due, 2));      // 2 landed
        q.Drop(99);                                 // unknown: no change
        due = q.Due(749, { 3 });
        CHECK(due.empty() && q.Waiting(3));
        due = q.Due(1, { 3 });
        CHECK(due.size() == 1 && Has(due, 3));      // the retry ran out: sent anyway
        CHECK(q.Empty());
        // a waiting player who died or left never goes
        q.Start({ 4, 5 }, 1500);
        q.Due(0, { 4, 5 });
        q.Drop(4);
        due = q.Due(2000, { 5 });
        CHECK(due.size() == 1 && Has(due, 5) && q.Empty());
        // Clear (Stop)
        q.Start({ 6 }, 1500);
        q.Due(0, { 6 });
        q.Clear();
        CHECK(q.Empty() && q.Due(5000, {}).empty());
        // nobody in the air: everyone at once (the old cast-down)
        q.Start({ 7, 8 }, 1500);
        CHECK(q.Due(0, {}).size() == 2 && q.Empty());
    }

    void TestEngineSource()
    {
        std::string const cpp = ReadFile(RfdDir() / "RazorfenDownsClimb.cpp");
        std::string const h = ReadFile(RfdDir() / "RazorfenDownsClimb.h");
        CHECK(!cpp.empty() && !h.empty());
        // the guard is paused at the cast-down, resumed in Finish (the end and Stop)
        std::size_t const castDown = cpp.find("void Climb::CastDown");
        CHECK(castDown != std::string::npos && cpp.find("->Pause(owner, _spec.guardPauseReason", castDown)
            != std::string::npos);
        std::size_t const finish = cpp.find("void Climb::Finish");
        CHECK(finish != std::string::npos && cpp.find("->Resume(owner, _spec.guardPauseReason", finish)
            != std::string::npos);
        std::size_t const stop = cpp.find("void Climb::Stop");
        CHECK(stop != std::string::npos && cpp.find("ClearStacks(owner", stop) != std::string::npos
            && cpp.find("Finish(owner);", stop) != std::string::npos);
        // GMs with .gm on are never cast down by default; the unselectable flag only when asked (§7 #12)
        CHECK(h.find("bool includeGameMasters = false;") != std::string::npos);
        CHECK(h.find("bool untargetableWhileOut = false;") != std::string::npos);
        CHECK(h.find("uint32 guardPauseReason = DungeonKit::kGuardPauseClimb;") != std::string::npos);
        // the flag the climb set is the only one it removes
        CHECK(cpp.find("_setUnselectable = true;") != std::string::npos);

        // user #56 C: the resumed block resumes the guard (once: _paused cleared) and holds its nobody-inside evade
        // before onResume; Finish releases the hold; onEnd only in Update's ended block, never in Stop
        std::size_t const resumed = cpp.find("if (r.resumed)");
        std::size_t const onResume = cpp.find("_spec.onResume(owner, first);");
        CHECK(resumed != std::string::npos && onResume != std::string::npos && onResume > resumed);
        std::size_t const hold = cpp.find("->HoldNoTargetEvade(owner, _spec.guardPauseReason", resumed);
        std::size_t const resume = cpp.find("->Resume(owner, _spec.guardPauseReason", resumed);
        std::size_t const cleared = cpp.find("_paused = false;", resumed);
        CHECK(hold < onResume && resume < onResume && cleared < onResume);
        std::size_t const ended = cpp.find("if (r.ended)");
        CHECK(ended != std::string::npos && ended > onResume);
        CHECK(cpp.find("_spec.onEnd(owner,", ended) != std::string::npos);
        CHECK(cpp.find("_spec.onEnd(") == cpp.find("_spec.onEnd(owner,", ended));     // the only call
        CHECK(cpp.find("->ReleaseNoTargetEvade(owner, _spec.guardPauseReason", finish) != std::string::npos);
        CHECK(cpp.find("_spec.onEnd", stop) == std::string::npos);

        // R-1-C m-2: only players in the fight (his threat list); a GM only by option, then without it
        std::size_t const counts = cpp.find("bool Counts(");
        CHECK(counts != std::string::npos
            && cpp.find("owner->GetThreatMgr().IsThreatenedBy(p, includeOffline)", counts) != std::string::npos
            && cpp.find("return includeGameMasters;", counts) != std::string::npos);
        CHECK(cpp.find("IsEngagedBy(") == std::string::npos);
        // RF-1 M1: the cast-down takes offline references (Feign Death, Vanish on the yell), the reach test does not
        CHECK(cpp.find("Counts(p, owner, _spec.includeGameMasters, /*includeOffline*/ true)", castDown)
            != std::string::npos);
        CHECK(cpp.find("Counts(p, owner, _spec.includeGameMasters, /*includeOffline*/ true)")
            == cpp.find("Counts(p, owner, _spec.includeGameMasters, /*includeOffline*/ true)", castDown));

        // D6H request 2: the cast-down goes through the queue; a waiting climber never counts as arrived
        CHECK(cpp.find("_queue.Start(landed, _spec.tuning.airborneRetryMs);", castDown) != std::string::npos);
        CHECK(cpp.find("_queue.Due(diff, airborne)") != std::string::npos);
        CHECK(cpp.find("!_queue.Waiting(raw)") != std::string::npos);
        std::size_t const reach = cpp.find("bool Climb::InReach(");
        CHECK(reach != std::string::npos && cpp.find("!_queue.Waiting(p->GetGUID().GetRawValue())", reach)
            != std::string::npos);
        CHECK(cpp.find("Counts(p, owner, _spec.includeGameMasters, /*includeOffline*/ false)", reach)
            != std::string::npos);
        CHECK(cpp.find("Counts(p, owner, _spec.includeGameMasters) && owner->GetDistance(p)") == std::string::npos);
        CHECK(cpp.find("MOVEMENTFLAG_FALLING | MOVEMENTFLAG_FALLING_FAR") != std::string::npos);
    }
}

int main()
{
    TestWarningAndLanding();
    TestStacks();
    TestArrivalResumeAndEnd();
    TestOutOfReachHoldsUntilSomeoneIsClose();
    TestSafetyAndEmpty();
    TestSpecNumbers();
    TestResumeThenEndOnce();
    TestCastDownQueue();
    TestEngineSource();
    return Report("razorfen_downs_climb_test");
}
