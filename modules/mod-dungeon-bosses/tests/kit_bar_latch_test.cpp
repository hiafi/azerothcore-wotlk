// Host tests for DungeonKitBarLatch.h (Razorfen Kraul KT-RFK H6, rule 86; RK LESSONS W14, flags F1 and F5): the
// latch's pure half driven through the engine half's call order (a bar that lands, is kicked, interrupted, lost at
// its end, refused, cast instantly, or ends with its caster dead; the school-lockout wait and its one line), and the
// source pins: DungeonKitBarLatch.cpp keeps that order, and no Razorfen Kraul file carries its own latch.
#include "DungeonKitBarLatch.h"
#include "check.h"
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <optional>
#include <sstream>
#include <string>

using namespace DungeonKit;

namespace
{
    std::uint32_t constexpr kHeal = 101;        // probe ids only (below the custom ranges); nothing is cast here
    std::uint32_t constexpr kBolt = 102;
    std::uint32_t constexpr kTagHeal = 1;
    std::uint32_t constexpr kTagBolt = 2;
    std::uint64_t constexpr kTarget = 0xF130000000001234ull;

    BarSpec const kHealBar{ .spell = kHeal, .tag = kTagHeal, .name = "heal", .kickable = true };
    BarSpec const kBoltBar{ .spell = kBolt, .tag = kTagBolt, .name = "bolt", .kickable = false, .retryMs = 1500 };

    std::string ReadFile(std::filesystem::path const& path)
    {
        std::ifstream in(path);
        std::stringstream ss;
        ss << in.rdbuf();
        return ss.str();
    }

    std::filesystem::path SrcDir()
    {
        return std::filesystem::path(__FILE__).parent_path().parent_path() / "src";
    }

    bool Has(std::string const& text, char const* needle)
    {
        return text.find(needle) != std::string::npos;
    }

    // The engine half's Start after its checks: arm, CastSpell (`landsInside`: an instant bar's OnSpellCast runs
    // inside it), then OK or a refusal.
    std::optional<BarResult> StartLike(BarLatch& latch, BarSpec const& spec, bool castOk, bool landsInside = false)
    {
        std::uint32_t const serial = latch.Arm(spec, kTarget);
        std::optional<BarResult> inside;
        if (landsInside)
            inside = latch.Landed(spec.spell);
        if (castOk)
            latch.Started(serial);
        else
            latch.Refused(serial);
        return inside;
    }

    void TestLanded()
    {
        BarLatch latch("rfk", "probe");
        CHECK(!latch.Armed() && latch.Spell() == 0 && latch.Tag() == 0);
        StartLike(latch, kHealBar, true);
        CHECK(latch.Armed() && latch.Spell() == kHeal && latch.Tag() == kTagHeal && latch.Target() == kTarget);
        CHECK(latch.Busy(false, true));                     // the bar is casting
        CHECK(!latch.Lost(true).has_value());               // still current: nothing ends
        CHECK(!latch.Landed(kBolt).has_value());            // another spell
        std::optional<BarResult> const r = latch.Landed(kHeal);
        CHECK(r && r->Landed() && r->tag == kTagHeal && r->spell == kHeal && r->target == kTarget);
        CHECK(r && !r->CountsAsKick() && r->retryMs == 0);
        CHECK(!latch.Armed() && !latch.Busy(false, false) && latch.Kicks() == 0);
        CHECK(!latch.Landed(kHeal).has_value());            // once only
    }

    // W14: the cast failed at its end (target dead, dreaming, out of sight): neither hook. The latch never gates on
    // its own flag, and Check ends it Lost with a retry and no kick.
    void TestLost()
    {
        BarLatch latch;
        StartLike(latch, kBoltBar, true);
        CHECK(latch.Armed());
        CHECK(!latch.Busy(false, false));                   // armed, spell gone: not busy, even without Check
        CHECK(latch.Busy(true, false));                     // casting something else still gates
        std::optional<BarResult> const r = latch.Lost(false);
        CHECK(r && r->end == BarEnd::Lost && r->tag == kTagBolt && r->retryMs == 1500 && !r->CountsAsKick());
        CHECK(!latch.Armed() && latch.Kicks() == 0);
        CHECK(!latch.Lost(false).has_value());

        // A kickable bar lost is retried too (no kick happened).
        StartLike(latch, kHealBar, true);
        std::optional<BarResult> const h = latch.Lost(false);
        CHECK(h && h->end == BarEnd::Lost && h->retryMs == 1000 && !h->CountsAsKick());
    }

    void TestKickAndInterrupt()
    {
        BarLatch latch;
        // A kick: the school is locked when OnSpellFailed runs (Spell::EffectInterruptCast locks, then interrupts).
        StartLike(latch, kHealBar, true);
        CHECK(!latch.Failed(kBolt, true, true).has_value());
        std::optional<BarResult> k = latch.Failed(kHeal, true, true);
        CHECK(k && k->end == BarEnd::Kicked && k->CountsAsKick() && k->retryMs == 0 && latch.Kicks() == 1);
        // A stun on a kickable bar: counts (the WC precedent), not retried.
        StartLike(latch, kHealBar, true);
        k = latch.Failed(kHeal, true, false);
        CHECK(k && k->end == BarEnd::Interrupted && k->CountsAsKick() && k->retryMs == 0 && latch.Kicks() == 2);
        // A must-land bar stopped anyway: retried, never a kick.
        StartLike(latch, kBoltBar, true);
        k = latch.Failed(kBolt, true, true);
        CHECK(k && k->end == BarEnd::Kicked && !k->CountsAsKick() && k->retryMs == 1500 && latch.Kicks() == 2);
        StartLike(latch, kBoltBar, true);
        k = latch.Failed(kBolt, true, false);
        CHECK(k && k->end == BarEnd::Interrupted && !k->CountsAsKick() && k->retryMs == 1500);
        CHECK(!latch.Armed());
    }

    // The death interrupt runs before JustDied: no kick on the corpse, no retry. Check on a dead caster: Died.
    void TestDied()
    {
        BarLatch latch;
        StartLike(latch, kHealBar, true);
        std::optional<BarResult> r = latch.Failed(kHeal, false, true);
        CHECK(r && r->end == BarEnd::Died && !r->CountsAsKick() && r->retryMs == 0 && latch.Kicks() == 0);
        StartLike(latch, kHealBar, true);
        r = latch.Lost(true, false);
        CHECK(r && r->end == BarEnd::Died && r->retryMs == 0);
        CHECK(!latch.Armed());
    }

    void TestStartOrder()
    {
        BarLatch latch;
        // An instant bar lands inside CastSpell: the arm came first, so OnSpellCast found it; nothing is left stale.
        std::optional<BarResult> const inside = StartLike(latch, kBoltBar, true, true);
        CHECK(inside && inside->Landed() && inside->tag == kTagBolt);
        CHECK(!latch.Armed() && !latch.Lost(false).has_value());

        // A refused cast disarms; an OnSpellFailed during Start is not a kick (the refusal is the result).
        std::uint32_t const serial = latch.Arm(kHealBar, kTarget);
        CHECK(!latch.Failed(kHeal, true, true).has_value());
        CHECK(!latch.Lost(false).has_value());              // not before Start returned either
        latch.Refused(serial);
        CHECK(!latch.Armed() && latch.Kicks() == 0);

        // A hook that started another bar inside CastSpell keeps it: the outer Start's refusal or OK does not touch it.
        std::uint32_t const outer = latch.Arm(kBoltBar, kTarget);
        CHECK(latch.Landed(kBolt).has_value());
        std::uint32_t const nested = latch.Arm(kHealBar, 0);
        CHECK(nested != outer);
        latch.Refused(outer);
        CHECK(latch.Armed() && latch.Spell() == kHeal);
        latch.Started(outer);
        CHECK(!latch.Lost(false).has_value());              // still inside the nested Start
        latch.Started(nested);
        CHECK(latch.Lost(false).has_value());
    }

    // R-1-S n1: one `bar-locked` line a lockout; a free school ends the lockout's note.
    void TestLockNote()
    {
        BarLatch latch;
        CHECK(!latch.NoteLock(false));
        CHECK(latch.NoteLock(true));
        CHECK(!latch.NoteLock(true));
        CHECK(!latch.NoteLock(true));
        CHECK(!latch.NoteLock(false));
        CHECK(latch.NoteLock(true));
        latch.Reset();
        CHECK(latch.NoteLock(true));
        CHECK(BarLatch::RetryMs(kHealBar) == 1000 && BarLatch::RetryMs(kBoltBar) == 1500);
        CHECK(BarLatch::RetryMs(BarSpec{ .spell = 1, .retryMs = 0 }) == 250);
    }

    void TestReset()
    {
        BarLatch latch;
        StartLike(latch, kHealBar, true);
        latch.Failed(kHeal, true, true);
        StartLike(latch, kHealBar, true);
        CHECK(latch.Armed() && latch.Kicks() == 1);
        latch.Reset();
        CHECK(!latch.Armed() && latch.Kicks() == 0 && !latch.Busy(false, true));
        CHECK(!latch.Landed(kHeal).has_value());
        CHECK(std::string(latch.Name()) == "none");
    }

    // The engine half keeps the order the pure half assumes.
    void TestSource()
    {
        std::string const cpp = ReadFile(SrcDir() / "Kit" / "DungeonKitBarLatch.cpp");
        CHECK(!cpp.empty());
        std::size_t const start = cpp.find("BarStart BarLatch::Start(");
        std::size_t const check = cpp.find("std::optional<BarResult> BarLatch::Check(");
        std::size_t const busy = cpp.find("bool BarLatch::Busy(");
        std::size_t const failed = cpp.find("std::optional<BarResult> BarLatch::OnSpellFailed(");
        std::size_t const cancel = cpp.find("void BarLatch::Cancel(");
        CHECK(start < check && check < busy && busy < failed && failed < cancel && cancel != std::string::npos);

        std::string const s = cpp.substr(start, check - start);
        // a stale bar is found by its live spell before it is cleared; casting anything is Busy
        CHECK(s.find("if (me->FindCurrentSpellBySpellId(_spec.spell))") < s.find("Unarm();"));
        CHECK(Has(s, "if (me->HasUnitState(UNIT_STATE_CASTING))"));
        // the lockout wait, then the arm, then the cast; a refusal disarms, OK marks it started
        std::size_t const locked = s.find("IsSchoolLocked(info->GetSchoolMask())");
        std::size_t const note = s.find("if (NoteLock(locked))");
        std::size_t const arm = s.find("Arm(spec, target ? target->GetGUID().GetRawValue() : 0)");
        std::size_t const cast = s.find("me->CastSpell(target, spec.spell, false)");
        std::size_t const refused = s.find("Refused(serial);");
        std::size_t const started = s.find("Started(serial);");
        CHECK(locked != std::string::npos && note != std::string::npos && arm != std::string::npos);
        CHECK(locked < note && note < arm && arm < cast && cast < refused && refused < started);
        CHECK(started != std::string::npos);

        std::string const c = cpp.substr(check, busy - check);
        CHECK(Has(c, "Lost(me->FindCurrentSpellBySpellId(_spec.spell) != nullptr,"));
        CHECK(Has(c, "\"bar-lost\""));
        std::string const b = cpp.substr(busy, failed - busy);
        CHECK(Has(b, "_armed && me->FindCurrentSpellBySpellId(_spec.spell)"));     // never the flag alone
        std::string const f = cpp.substr(failed, cancel - failed);
        CHECK(Has(f, "IsSchoolLocked(spell->GetSchoolMask())") && Has(f, "Failed(spell->Id, me->IsAlive(), locked)"));
        std::string const x = cpp.substr(cancel);
        CHECK(x.find("Unarm();") < x.find("me->InterruptNonMeleeSpells(false, spell);"));
        CHECK(x.find("me->InterruptNonMeleeSpells(false, spell);") != std::string::npos);
    }

    // Rule 86: every Razorfen Kraul bar uses this latch, never a per-boss copy.
    void TestNoCopies()
    {
        std::filesystem::path const dir = SrcDir() / "RazorfenKraul";
        if (!std::filesystem::exists(dir))
            return;
        int copies = 0;
        for (auto const& entry : std::filesystem::directory_iterator(dir))
        {
            std::string const ext = entry.path().extension().string();
            if (ext != ".cpp" && ext != ".h")
                continue;
            std::string const text = ReadFile(entry.path());
            for (char const* needle : { "\"bar-lost\"", "\"bar-locked\"", "IsSchoolLocked(", "BarLost(" })
                if (Has(text, needle))
                {
                    std::printf("kit_bar_latch_test: %s carries its own latch (%s): use DungeonKit::BarLatch\n",
                        entry.path().filename().string().c_str(), needle);
                    ++copies;
                }
        }
        CHECK(copies == 0);
    }
}

int main()
{
    TestLanded();
    TestLost();
    TestKickAndInterrupt();
    TestDied();
    TestStartOrder();
    TestLockNote();
    TestReset();
    TestSource();
    TestNoCopies();
    return Report("kit_bar_latch_test");
}
