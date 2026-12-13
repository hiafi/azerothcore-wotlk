// Host tests for JargbaLogic.h (D2): the slice, the slot and the health (S0's stub checks); the spell ids and the drill
// tags (G1's row 3 numbers); the kit a role gets; Break the Hold's ledger (F26: damage plus healing, healing in
// full since R2 A, the s10 R1 900 / 21,500 thresholds and the bots' break times); the shared wounds, their per-hold
// cap, the tank's exclusion (R-1-A Q1 B) and no splash (R1 A); Reclaim's rule 88 default (skip); the bodies a
// Dominate Mind takes; the normal hold's end; the Mending cap; the kit cadence; the heroic fifth body; and the boss
// file's source pins (W15 SummonSet, rule 86 latch per tick on both AIs, NoAssist in the body AI, the heal hook,
// the descriptor with the Mending kick window).
#include "../src/RazorfenKraul/JargbaLogic.h"
#include "check.h"
#include <cmath>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>
#include <string>

using namespace RazorfenKraulRework;
using namespace RazorfenKraulJargba;

namespace
{
    std::string ReadFile(std::filesystem::path const& path)
    {
        std::ifstream in(path);
        std::stringstream text;
        text << in.rdbuf();
        return text.str();
    }

    std::size_t Count(std::string const& text, std::string const& what)
    {
        std::size_t n = 0;
        for (std::size_t at = text.find(what); at != std::string::npos; at = text.find(what, at + what.size()))
            ++n;
        return n;
    }

    std::string BossFile()
    {
        return ReadFile(std::filesystem::path(__FILE__).parent_path().parent_path() / "src" / "RazorfenKraul"
            / "boss_death_speaker_jargba_rework.cpp");
    }

    // The text of `struct <name>` up to the next top-level struct or class.
    std::string StructBody(std::string const& text, std::string const& name)
    {
        std::size_t const at = text.find("\nstruct " + name);
        if (at == std::string::npos)
            return {};
        std::size_t next = text.find("\nstruct ", at + 1);
        std::size_t const cls = text.find("\nclass ", at + 1);
        if (cls != std::string::npos && (next == std::string::npos || cls < next))
            next = cls;
        return text.substr(at, next == std::string::npos ? std::string::npos : next - at);
    }

    void TestStub()
    {
        CHECK(kSpellsReservation.Contains(kSpellSlice.first));
        CHECK(kSpellsReservation.Contains(kSpellSlice.last));
        CHECK(kSpellSlice.first == kSpellsJargba.first);
        CHECK(kSpellSlice.last == kSpellsJargba.last);
        CHECK(kSpellsUsed <= kSpellSlice.Size());
        CHECK(kSlot == BOSS_JARGBA);
        double const built = std::ceil(double(kBaseHealthPaladin27) * double(HealthModifier::kJargba));
        CHECK(std::fabs(built - double(Health::kJargba.normal)) <= 5.0);
        CHECK(Health::kJargba.heroic > Health::kJargba.normal);
    }

    void TestIds()
    {
        CHECK(SPELL_DOMINATE_MIND == 220490);
        CHECK(SPELL_MENDING == 220497);
        CHECK(SPELL_STOLEN_STRIKE == 220511);
        CHECK(kSpellsUsed == 22);
        CHECK(NPC_BODY == 301882);
        CHECK(NPC_STOLEN_BODY == 301882);
        // G1's drill row 3 numbers (BM MechanicDrill.h kRfkTagJb*), the same tag for the same mechanic (rule 29)
        std::set<std::uint32_t> tags;
        for (DrillTag const& t : RazorfenKraulJargba::kDrillTags)
        {
            CHECK(t.tag >= 770 && t.tag <= 779);
            tags.insert(t.tag);
        }
        CHECK(tags.size() == RazorfenKraulJargba::kDrillTags.size());
        CHECK(TAG_DPS_ON_BODY == 770 && TAG_LOOSE == 771 && TAG_MIGHT == 772 && TAG_FURY == 773);
        CHECK(TAG_MENDING == 774 && TAG_AIM == 775 && TAG_RECLAIM == 776);
        // live: the shapes and Reclaim; drill only: the two judges and the unkicked Mending
        for (DrillTag const& t : RazorfenKraulJargba::kDrillTags)
            CHECK(t.live == (t.tag == TAG_MIGHT || t.tag == TAG_FURY || t.tag == TAG_AIM || t.tag == TAG_RECLAIM));
    }

    void TestKits()
    {
        CHECK(KitFor(true, false, true) == Kit::Might);
        CHECK(KitFor(true, true, false) == Kit::Might);        // the tank read wins
        CHECK(KitFor(false, true, false) == Kit::Mending);
        CHECK(KitFor(false, true, true) == Kit::Mending);
        CHECK(KitFor(false, false, true) == Kit::Fury);
        CHECK(KitFor(false, false, false) == Kit::Aim);
        CHECK(TankPicksUpBody(false));                         // a body on a DPS or healer: the tank takes it
        CHECK(!TankPicksUpBody(true));                         // a body already on the tank: back to Jargba
        CHECK(std::string(KitName(Kit::Aim)) == "aim");
        // cadence: 3 s after the body steps out, every 6 s; Mending 6 s, heroic 10 s
        CHECK(Tune::kKitFirstMs == 3000);
        CHECK(KitEveryMs(Kit::Might, false) == 6000 && KitEveryMs(Kit::Might, true) == 6000);
        CHECK(KitEveryMs(Kit::Mending, false) == 6000 && KitEveryMs(Kit::Mending, true) == 10000);
        // the spec's numbers
        CHECK(Tune::kMightPct(false) == 40.f && Tune::kMightPct(true) == 70.f);
        CHECK(Tune::kFuryPct(false) == 40.f && Tune::kFuryPct(true) == 70.f);
        CHECK(Tune::kAimPct(false) == 30.f && Tune::kAimPct(true) == 50.f);
        CHECK(Tune::kMightConeYd == 8.f && Tune::kFuryYd == 8.f && Tune::kAimYd == 5.f);
        CHECK(Tune::kMendingHealPct(false) == 3 && Tune::kMendingHealPct(true) == 10);
        // heroic at least normal on every hit and the pulse (rule: heroic against normal)
        CHECK(Tune::kMightTankHitHundredths(true) >= Tune::kMightTankHitHundredths(false));
        CHECK(Tune::kListenHundredths(false) == 300 && Tune::kListenHundredths(true) == 500);
        CHECK(Tune::kBoltHundredths(true) >= Tune::kBoltHundredths(false));
        // a normal hold shows two moves: at 3 s and 9 s, both inside 15 s
        CHECK(Tune::kKitFirstMs + Tune::kKitEveryMs + Tune::kKitCastMs <= Tune::kHoldMs);
    }

    void TestMending()
    {
        CHECK(MendingAllowed(0, false));
        CHECK(MendingAllowed(1, false));
        CHECK(!MendingAllowed(2, false));       // two per hold cap it at 6%
        CHECK(MendingAllowed(2, true));
        CHECK(MendingAllowed(50, true));        // heroic: no cap
    }

    void TestLedger()
    {
        CHECK(Tune::kBreakAt(false) == 900);    // s10 R1 A (was 1,400, s7 #4 A)
        CHECK(Tune::kBreakAt(true) == 21500);   // s10 RF-1 Q1 A (F-1c's 8,400 used a 233 DPS bot basis)
        CHECK(Tune::kBreakAt(true) * 20 == Health::kJargba.heroic);    // 5% of 430,000
        HoldLedger l;
        CHECK(!l.Broken(false));
        l.AddDamage(600);
        CHECK(!l.Broken(false));
        l.AddHealing(299);
        CHECK(l.Credit(false) == 899 && !l.Broken(false));
        l.AddHealing(1);
        CHECK(l.Broken(false));
        // heroic: healing in full (R2 A, CLEAR1; was half)
        CHECK(Tune::kHealWeightPct(false) == 100 && Tune::kHealWeightPct(true) == 100);
        HoldLedger h;
        h.AddHealing(21500);
        CHECK(h.Credit(true) == 21500 && h.Broken(true));
        HoldLedger h2;
        h2.AddDamage(10000);
        h2.AddHealing(11499);
        CHECK(h2.Credit(true) == 21499 && !h2.Broken(true));
        CHECK(h2.Credit(false) == 21499);
        // Rule 20 (s10 R1 A), the bots' speed doubled by Out of Body. Normal: a DPS spirit at 30-60 DPS (60-120
        // doubled, mid 90) breaks in about 10 s, inside the 15 s hold; the weakest (60 doubled) needs the whole 15 s.
        auto secondsToBreak = [](std::uint32_t perSecond, bool heroic)
        {
            HoldLedger t;
            std::uint32_t s = 0;
            while (!t.Broken(heroic) && s < 1000)
            {
                t.AddDamage(perSecond);
                ++s;
            }
            return s;
        };
        CHECK(secondsToBreak(90, false) == 10);
        CHECK(secondsToBreak(120, false) == 8);
        CHECK(secondsToBreak(60, false) * 1000 <= Tune::kHoldMs);
        // heroic, s10 RF-1 Q1 A: about 600 per DPS bot, 1,200 doubled, breaks in 18 s (a new body every 20 s); the
        // 500-700 band (1,000-1,400 doubled) breaks in 16-22 s
        CHECK(secondsToBreak(1200, true) == 18);
        CHECK(secondsToBreak(1194, true) == 19);
        CHECK(secondsToBreak(1200, true) * 1000 <= Tune::kDominateEveryMs(true));
        CHECK(secondsToBreak(1400, true) == 16);
        CHECK(secondsToBreak(1000, true) == 22);
        // a healer spirit (full credit since R2 A): 1,200 effective healing a second doubled matches a DPS spirit
        HoldLedger healer;
        std::uint32_t hs = 0;
        while (!healer.Broken(true) && hs < 1000)
        {
            healer.AddHealing(1200);
            ++hs;
        }
        CHECK(hs == 18);
        // the spec's own group (117 x 2 a second on normal) breaks in under 4 s
        CHECK(secondsToBreak(234, false) == 4);
    }

    void TestWounds()
    {
        // normal: half, capped by what the hold already passed
        CHECK(WoundShare(1000, false, 0, 822) == 500);
        CHECK(WoundShare(1000, false, 500, 822) == 322);
        CHECK(WoundShare(1000, false, 822, 822) == 0);
        CHECK(WoundShare(1000, false, 900, 822) == 0);
        CHECK(WoundShare(1, false, 0, 822) == 0);          // half of 1 rounds down
        // heroic: all of it, no cap
        CHECK(WoundShare(1000, true, 0, 0) == 1000);
        CHECK(WoundShare(1000, true, 1000000, 0) == 1000);
        CHECK(Tune::kWoundCapPct(false) == 50 && Tune::kWoundCapPct(true) == 0);
        CHECK(Tune::kWoundSharePct(false) == 50 && Tune::kWoundSharePct(true) == 100);
        // s10 R-1-A Q1 B: the tank's damage to a body never passes; everyone else's does
        CHECK(!WoundsPass(true, true));
        CHECK(WoundsPass(false, true));
        CHECK(!Tune::kTankWoundsPass);
        // R1 A (CLEAR1): splash from an attacker that did not choose the body never passes
        CHECK(!WoundsPass(false, false));
        CHECK(!WoundsPass(true, false));
        CHECK(!Tune::kSplashWoundsPass);
    }

    void TestBodiesAndHolds()
    {
        CHECK(BodiesFor(100) == 1);
        CHECK(BodiesFor(50) == 1);
        CHECK(BodiesFor(49) == 2);
        CHECK(BodiesFor(0) == 2);
        CHECK(!HoldExpired(14999, false));
        CHECK(HoldExpired(15000, false));
        CHECK(!HoldExpired(1000000, true));     // heroic holds never end
        CHECK(Tune::kDominateFirstMs == 10000);
        CHECK(Tune::kDominateEveryMs(false) == 30000 && Tune::kDominateEveryMs(true) == 20000);
        CHECK(Tune::kSpiritRefreshMs < Tune::kSpiritAuraMs);
        // the fifth body
        CHECK(NoBodyLeft(5, 0));
        CHECK(!NoBodyLeft(5, 1));
        CHECK(!NoBodyLeft(0, 0));               // a wipe is not a fifth body
        CHECK(Tune::kFifthDelayMs >= 1500);
        // Reclaim
        CHECK(Tune::kReclaimMs == 6000 && Tune::kWholeAgainMs == 10000 && Tune::kWholeAgainPct == 20);
        CHECK(Tune::kReelPct == 25 && Tune::kReelMs == 5000);
        // rule 88 (R-1-A m4): a Soak on clean floor is always entered; one in a hazard is skipped by default and
        // entered only when paid (MustMeet)
        CHECK(!Tune::kReclaimMustMeet);
        CHECK(ReclaimEntered(false));
        CHECK(!ReclaimEntered(true));
        CHECK(ReclaimEntered(false, true) && ReclaimEntered(true, true));
        CHECK(!Tune::kCloneFallbackOnly);       // s7 #10 A: Clone Me! first
    }

    void TestSource()
    {
        std::string const text = BossFile();
        CHECK(!text.empty());
        // rule 86: the kit's latch on both casting units, checked every tick; no local latch
        CHECK(Count(text, "DungeonKit::BarLatch _bars") == 2);
        CHECK(Count(text, "if (auto r = _bars.Check(me))") == 2);
        CHECK(text.find("bar-lost") == std::string::npos);
        CHECK(text.find("IsSchoolLocked(") == std::string::npos);
        // W15 / rule 87: the bodies in S0's SummonSet, despawned through it
        CHECK(text.find("RazorfenKraulKit::SummonSet _bodies;") != std::string::npos);
        CHECK(text.find("_bodies.DespawnAll(me);") != std::string::npos);
        // rule 29: the body AI calls NoAssist before UpdateVictim too
        std::string const body = StructBody(text, "npc_rfk_stolen_body");
        CHECK(!body.empty());
        std::size_t const update = body.find("void UpdateAI(");
        CHECK(update != std::string::npos);
        std::size_t const assist = body.find("RazorfenKraulRework::NoAssist(me);", update);
        std::size_t const victim = body.find("UpdateVictim()", update);
        CHECK(assist != std::string::npos && victim != std::string::npos && assist < victim);
        CHECK(Count(text, "RazorfenKraulRework::NoAssist(me);") == 2);
        // both AIs registered (the body's ScriptName is bound by the DT row), the heal ledger hook (F26)
        CHECK(text.find("RegisterDungeonReworkCreatureAI(npc_rfk_stolen_body,") != std::string::npos);
        CHECK(text.find("UNITHOOK_ON_HEAL") != std::string::npos);
        CHECK(text.find("new rfk_jargba_heal_ledger();") != std::string::npos);
        // s7 #10 A: the player casts Clone Me! on the body; the fallback is the native display
        CHECK(text.find("player->CastSpell(body, SPELL_CLONE_ME, true)") != std::string::npos);
        CHECK(text.find("GetNativeDisplayId()") != std::string::npos);
        // the descriptor: Mending on the interrupt list, the body ignored by DPS but kickable (R-1-A M1, RF-1 MJ-1:
        // BM's KicksOk; no ignore lift, no Damage hold) and picked up by the tank
        CHECK(text.find("d.interrupts.emplace_back(NPC_BODY, SPELL_MENDING") != std::string::npos);
        CHECK(text.find("d.ignores.push_back(IgnoreEntry(NPC_BODY).For(Who::Dps).KicksOk());") != std::string::npos);
        CHECK(Count(text, "IgnoreEntry(NPC_BODY") == 1);
        CHECK(text.find("HoldEntry::Damage(NPC_BODY") == std::string::npos);
        CHECK(text.find("Condition::Custom(mending)") == std::string::npos);
        // R-1-A Q1 B: the shared wounds read the attacker's role; rule 88: MustMeet only when paid
        CHECK(text.find("if (!WoundsPass(") != std::string::npos);
        CHECK(text.find("if (Tune::kReclaimMustMeet)") != std::string::npos);
        CHECK(text.find("d.targets.emplace_back(NPC_BODY, int8(2), Who::Tank,") != std::string::npos);
        // CLEAR1: the tank's pickup is gated on the body not already being on his victim
        CHECK(text.find("return TankPicksUpBody(tank && body->GetVictim() == tank);") != std::string::npos);
        // every live tag is posted, the drill-only ones never
        for (char const* tag : { "Tag(TAG_MIGHT)", "Tag(TAG_FURY)", "Tag(TAG_AIM)", "Tag(TAG_RECLAIM)" })
            CHECK(text.find(tag) != std::string::npos);
        for (char const* tag : { "Tag(TAG_DPS_ON_BODY)", "Tag(TAG_LOOSE)", "Tag(TAG_MENDING)" })
            CHECK(text.find(tag) == std::string::npos);
        // Reclaim never posts a MissedSoak (an optional claim)
        CHECK(text.find("MissedSoak(BossMechanics::MissedSoakMode::Never)") != std::string::npos);
    }
}

int main()
{
    TestStub();
    TestIds();
    TestKits();
    TestMending();
    TestLedger();
    TestWounds();
    TestBodiesAndHolds();
    TestSource();
    return Report("razorfen_kraul_jargba_test");
}
