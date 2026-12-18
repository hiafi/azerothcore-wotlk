// Host tests for CelebrasLogic.h and boss_celebras_the_cursed_rework.cpp (D5, Celebras the Cursed): the spell slice,
// the tag block (G1's numbers) and the creature slice, the entry and the key, the health against the HealthModifier,
// the Tune numbers against the build spec (S:870-1068), the pure rules (the cycle clock, the treant rise, the burn,
// Cursed Vigor, the channel pulses, the spirit's arithmetic on both difficulties, the heroic pool) and the source rules
// (NoAssist before UpdateVictim in every AI that fights, the arena guard, the registrations, the kick-safe channel
// cast, the rule 30 scripted hits, the healer-only Stack).
#include "../src/Maraudon/CelebrasLogic.h"
#include "check.h"
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>
#include <string>

using namespace Celebras;
namespace R = MaraudonRework;

namespace
{
    std::filesystem::path SourceDir()
    {
        return std::filesystem::path(__FILE__).parent_path().parent_path() / "src" / "Maraudon";
    }

    std::string ReadFile(std::filesystem::path const& path)
    {
        std::ifstream in(path);
        std::stringstream text;
        text << in.rdbuf();
        return text.str();
    }

    bool Has(std::string const& text, std::string const& what)
    {
        return text.find(what) != std::string::npos;
    }

    bool Near(float a, float b, float eps = 1e-4f)
    {
        return std::fabs(a - b) <= eps;
    }

    // The angle between two bearings, 0 to pi.
    float AngleBetween(float a, float b)
    {
        float d = std::fabs(a - b);
        while (d > DungeonKit::kTwoPi)
            d -= DungeonKit::kTwoPi;
        return d > DungeonKit::kPi ? DungeonKit::kTwoPi - d : d;
    }

    void TestSliceAndTags()
    {
        CHECK(kSpellSlice.first == 222550 && kSpellSlice.last == 222619);
        CHECK(R::kSpellsReservation.Contains(kSpellSlice.first) && R::kSpellsReservation.Contains(kSpellSlice.last));
        CHECK(kSpellsUsed <= kSpellSlice.Size());
        CHECK(kTagBlock.first == 1280 && kTagBlock.last == 1299);
        CHECK(R::kDrillTagBlock.Contains(kTagBlock.first) && R::kDrillTagBlock.Contains(kTagBlock.last));
        CHECK(kCreatureSlice.first == 302060 && kCreatureSlice.last == 302069);
        CHECK(R::kCreaturesReservation.Contains(kCreatureSlice.first)
            && R::kCreaturesReservation.Contains(kCreatureSlice.last));
        CHECK(Tune::kWarnFloorMs >= 1500);

        // Every spell in the slice, each once (the DT file declares the same offsets).
        std::set<std::uint32_t> const spells{ SPELL_WRATH_BAR, SPELL_WRATH_HIT, SPELL_TWISTED, SPELL_TWISTED_HIT,
            SPELL_TWISTED_SLOW, SPELL_SHADE_TWISTED, SPELL_ROOTS_BAR, SPELL_ROOTS, SPELL_CURSE_HIT, SPELL_TORN_HIT,
            SPELL_LUCID, SPELL_BURN, SPELL_VIGOR, SPELL_VIGOR_H, SPELL_TRANQUILITY, SPELL_TRANQUILITY_HEAL,
            SPELL_SPIRIT_LOOK, SPELL_SHADE_LOOK, SPELL_STEP_OUT, SPELL_RISE };
        CHECK(spells.size() == kSpellsUsed);
        for (std::uint32_t id : spells)
            CHECK(kSpellSlice.Contains(id));
        CHECK(*spells.begin() == 222550 && *spells.rbegin() == 222569);

        // G1-TAGS-READY row 5 (BM MechanicDrill.h kMaraTagCe*): the same number for the same mechanic.
        CHECK(TAG_KEEPER == 1280);
        CHECK(TAG_TWISTED == 1281);
        CHECK(TAG_SHADE_TWISTED == 1282);
        CHECK(TAG_TREANT == 1283);
        CHECK(TAG_ROOTS == 1284);
        CHECK(TAG_TORN == 1285);
        CHECK(TAG_WRATH == 1286);
        CHECK(kTagBlock.Contains(TAG_WRATH));

        CHECK(NPC_SPIRIT_OF_CELEBRAS == 302060 && NPC_SHADE_OF_THE_CURSE == 302061);
        CHECK(R::NPC_CORRUPT_FORCE == 13743);
        CHECK(kGuardSpawnIds[0] == 55107 && kGuardSpawnIds[1] == 55108 && kGuardSpawnIds[2] == 55109);
    }

    void TestEntryAndKey()
    {
        CHECK(kSlot == R::SLOT_CELEBRAS && kSlot == 3);
        CHECK(std::string(kKey) == R::kBossKeys[kSlot]);
        CHECK(kEntry == 12225);
    }

    void TestHealth()
    {
        // Built health = ceil(basehp0 x HealthModifier): within 5 of the section 3.6 normal number.
        double const built = std::ceil(double(R::kBaseHealthPaladin46) * double(R::HealthModifier::kCelebras) - 1e-6);
        CHECK(built >= double(R::Health::kCelebras.normal));
        CHECK(built <= double(R::Health::kCelebras.normal) + 5.0);
        CHECK(Tune::kHealth.normal == R::Health::kCelebras.normal);
        CHECK(Tune::kHealth.heroic == R::Health::kCelebras.heroic);
        CHECK(Tune::kHealth.heroic > Tune::kHealth.normal);
        CHECK(Tune::kHealth.normal == 250000 && Tune::kHealth.heroic == 630000);
        // The units (section 3.6 = the spec, S:1018-1022, S:990-992).
        CHECK(Tune::kTreantHealth.normal == 2400 && Tune::kTreantHealth.heroic == 7000);
        CHECK(Tune::kSpiritHealth.normal == 6000 && Tune::kSpiritHealth.heroic == 46000);
        CHECK(Tune::kShadeHealth == 9000);
    }

    // Every number of the build spec (S:880-1012).
    void TestTune()
    {
        CHECK(Tune::kSpiritFirstMs == 10000 && Tune::kSpiritEveryMs == 20000 && Tune::kSpiritChannelMs == 10000);
        CHECK(Near(Tune::kSpiritDistYd, 15.f) && Near(Tune::kHealCircleYd, 8.f));
        CHECK(Tune::kHealPct == 3 && Tune::kHealTickMs == 1000);
        CHECK(Near(Tune::kBurnPct, 8.f) && Tune::kLucidMs == 5000 && Tune::kLucidTakenPct == 30);
        CHECK(Near(Tune::kTornPct.normal, 20.f) && Near(Tune::kTornPct.heroic, 40.f));
        CHECK(Near(Tune::kVigorPctPerStack, 10.f) && Tune::kVigorCap == 5 && Tune::kVigorLostEveryMs == 10000);
        CHECK(Tune::kVigorCeiling > Tune::kVigorCap);
        CHECK(Tune::kTreantsPerWave == 3 && Tune::kTreantCap == 6);
        CHECK(Near(Tune::kTreantRiseYd, 18.f) && Near(Tune::kTreantArcDeg, 120.f) && Near(Tune::kTreantSpeed, 3.5f));
        CHECK(Tune::kTearPerSec.normal == 500 && Tune::kTearPerSec.heroic == 1500);
        CHECK(Tune::kTwistedLeadMs == 4000 && Tune::kTwistedMs == 6000 && Tune::kTwistedPulseMs == 2000);
        CHECK(Tune::kTwistedPulses * Tune::kTwistedPulseMs == Tune::kTwistedMs);
        CHECK(Near(Tune::kTwistedPct.normal, 8.f) && Near(Tune::kTwistedPct.heroic, 15.f));
        CHECK(Tune::kTwistedSpirit.normal == 1500 && Tune::kTwistedSpirit.heroic == 4000);
        CHECK(Tune::kTwistedSlowPct == 50);
        CHECK(Near(Tune::kShadeDistYd, 30.f));
        CHECK(Tune::kRootsCastMs == 1500 && Tune::kRootsMs == 6000 && Tune::kRootsTickMs == 2000);
        CHECK(Tune::kRootsHundredthsPerTick.normal == 200 && Tune::kRootsHundredthsPerTick.heroic == 500);
        CHECK(Tune::kCurseEveryMs == 5000 && Near(Tune::kCursePct.normal, 4.f) && Near(Tune::kCursePct.heroic, 6.f));
        CHECK(Tune::kWrathCastMs == 2000 && Tune::kWrathEveryMs == 3000);
        CHECK(Near(Tune::kWrathPct.normal, 10.f) && Near(Tune::kWrathPct.heroic, 18.f));
        CHECK(Tune::kSpiritReturnH == 6000);
        // Rule 7: every bar the bots read is at least the floor.
        CHECK(Tune::kRootsCastMs >= Tune::kWarnFloorMs && Tune::kWrathCastMs >= Tune::kWarnFloorMs);
        // The room: the treant arc (15 + 18) and the Shade (30) inside the 60 yd cap.
        CHECK(Tune::kSpiritDistYd + Tune::kTreantRiseYd < R::kCelebrasCapYd);
        CHECK(Tune::kShadeDistYd < R::kCelebrasCapYd);
    }

    void TestCycleClock()
    {
        CHECK(SpiritAtMs(0) == 10000);
        CHECK(SpiritAtMs(1) == 30000);
        CHECK(SpiritAtMs(5) == 110000);
        // Each spirit is gone before the next steps out; Lucid ends before it too.
        CHECK(SpiritAtMs(0) + Tune::kSpiritChannelMs + Tune::kLucidMs < SpiritAtMs(1));
        // His channel starts 4 s in and its last pulse is the spirit's last second.
        CHECK(Tune::kTwistedLeadMs + Tune::kTwistedMs == Tune::kSpiritChannelMs);
        CHECK(PulsesDueByTimer(0) == 0);
        CHECK(PulsesDueByTimer(1999) == 0);
        CHECK(PulsesDueByTimer(2000) == 1);
        CHECK(PulsesDueByTimer(4000) == 2);
        CHECK(PulsesDueByTimer(5999) == 2);
        CHECK(PulsesDueByTimer(6000) == 2);         // the third is the channel's end (OnChannelFinished)
        CHECK(PulsesDueByTimer(60000) == 2);
    }

    void TestRise()
    {
        CHECK(RiseCount(0) == 3);
        CHECK(RiseCount(2) == 3);
        CHECK(RiseCount(3) == 3);
        CHECK(RiseCount(4) == 2);
        CHECK(RiseCount(5) == 1);
        CHECK(RiseCount(6) == 0);
        CHECK(RiseCount(9) == 0);
        // A sequence: nobody kills a treant; the guards (3) walk at spirit 1, then 3 rise, then the cap holds.
        std::uint32_t alive = 3;
        alive += RiseCount(alive);
        CHECK(alive == 6);
        CHECK(RiseCount(alive) == 0);
        alive -= 2;     // two killed
        CHECK(RiseCount(alive) == 2);

        // The arc: the middle one straight out from him through the spirit, the others 60 degrees each side.
        for (float outward : { 0.f, 1.f, 3.f, 5.9f })
        {
            std::array<float, Tune::kTreantsPerWave> const b = RiseBearings(outward);
            CHECK(Near(AngleBetween(b[1], outward), 0.f));
            CHECK(Near(AngleBetween(b[0], outward), DungeonKit::kPi / 3.f, 1e-3f));
            CHECK(Near(AngleBetween(b[2], outward), DungeonKit::kPi / 3.f, 1e-3f));
            CHECK(Near(AngleBetween(b[0], b[2]), 2.f * DungeonKit::kPi / 3.f, 1e-3f));
            for (float x : b)
                CHECK(x >= 0.f && x < DungeonKit::kTwoPi);
            // Away from him: every rise point is farther from him than the spirit (15 + 18 at <= 60 degrees off).
            for (float x : b)
            {
                DungeonKit::Vec2 const spirit = DungeonKit::Advance({ 0.f, 0.f }, outward, Tune::kSpiritDistYd);
                DungeonKit::Vec2 const rise = DungeonKit::Advance(spirit, x, Tune::kTreantRiseYd);
                CHECK(std::hypot(rise.x, rise.y) > Tune::kSpiritDistYd);
            }
        }
        // The Shade: the far side from the spirit.
        CHECK(Near(AngleBetween(ShadeBearing(0.5f), 0.5f), DungeonKit::kPi, 1e-3f));
        CHECK(Near(AngleBetween(ShadeBearing(4.0f), 4.0f), DungeonKit::kPi, 1e-3f));
        CHECK(ShadeBearing(4.0f) >= 0.f && ShadeBearing(4.0f) < DungeonKit::kTwoPi);
    }

    void TestBurnAndVigor()
    {
        CHECK(BurnAmount(250000, 250000) == 20000);
        CHECK(BurnAmount(630000, 630000) == 50400);
        CHECK(BurnAmount(250000, 15000) == 14999);  // never the killing blow
        CHECK(BurnAmount(250000, 1) == 0);
        CHECK(BurnAmount(250000, 0) == 0);
        // Six burns are 48% of his health (S:997).
        CHECK(6 * BurnAmount(630000, 630000) == 302400);

        CHECK(VigorNext(0, false) == 1);
        CHECK(VigorNext(4, false) == 5);
        CHECK(VigorNext(5, false) == 5);    // normal cap
        CHECK(VigorNext(5, true) == 6);     // heroic, the keeper lost
        CHECK(VigorNext(Tune::kVigorCeiling, true) == Tune::kVigorCeiling);
        CHECK(Near(VigorFactor(0), 1.f));
        CHECK(Near(VigorFactor(5), 1.5f));
        CHECK(Near(VigorFactor(10), 2.f));
        // Heroic stacking after a loss: one each 10 s up to the ceiling (logged), 10 min of it.
        std::uint32_t stacks = 1;
        for (int i = 0; i < 200; ++i)
            stacks = VigorNext(stacks, true);
        CHECK(stacks == Tune::kVigorCeiling);
        CHECK(Tune::kVigorCeiling * Tune::kVigorLostEveryMs >= 600000);
    }

    // The spirit's arithmetic (S:925-927): normal, a fresh 6,000 each channel.
    void TestNormalArithmetic()
    {
        std::uint32_t const hp = Tune::kSpiritHealth.normal;
        CHECK(SpiritAfter(hp, false, 3, 0, 0) == 1500);     // a full Twisted Tranquility: survives, barely
        CHECK(SpiritAfter(hp, false, 0, 0, 5) == 3500);     // one treant for the last 5 s: survives
        CHECK(SpiritAfter(hp, false, 0, 0, 12) == 0);       // all three for 4 s: dead
        CHECK(SpiritAfter(hp, false, 3, 0, 3) == 0);        // both failures together: dead
        CHECK(SpiritAfter(hp, false, 1, 0, 0) == 4500);     // kicked after one pulse
        Keeper k = Keeper::For(false);
        CHECK(k.StepOutHealth() == 6000);
        k.Finished(100);
        CHECK(k.StepOutHealth() == 6000);                   // normal never banks
        k.Died();
        CHECK(!k.lost && k.StepOutHealth() == 6000);        // a torn spirit returns at full next cycle
    }

    // Heroic: one 46,000 pool (S:977-994; 40,000 in the spec, raised by user ruling D5 Q7 B so the spec's cycle
    // counts hold with the in-cycle order: damage lands before the +6,000 return).
    void TestHeroicPool()
    {
        Keeper k = Keeper::For(true);
        CHECK(k.pool == 46000 && k.StepOutHealth() == 46000 && !k.lost);
        // A clean cycle (both kicked before a pulse, no treant): +6,000 to the cap.
        k.Finished(SpiritAfter(k.StepOutHealth(), true, 0, 0, 0));
        CHECK(k.pool == 46000);
        // A full Shade channel every cycle: 12,000 lost, 6,000 back: it finishes six cycles and dies in the seventh,
        // so it lasts a 2 min fight (six cycles), the spec's "lasts the fight".
        k = Keeper::For(true);
        std::uint32_t cycles = 0;
        for (; cycles < 12; ++cycles)
        {
            std::uint32_t const left = SpiritAfter(k.StepOutHealth(), true, 0, 3, 0);
            if (!left)
                break;
            k.Finished(left);
        }
        CHECK(cycles == 6);
        // Both channels missed every cycle (24,000 a cycle): dead in the third cycle, as the spec says.
        k = Keeper::For(true);
        std::uint32_t left = SpiritAfter(k.StepOutHealth(), true, 3, 3, 0);
        CHECK(left == 22000);
        k.Finished(left);
        CHECK(k.pool == 28000);
        left = SpiritAfter(k.StepOutHealth(), true, 3, 3, 0);
        CHECK(left == 4000);
        k.Finished(left);
        CHECK(k.pool == 10000);
        left = SpiritAfter(k.StepOutHealth(), true, 3, 3, 0);
        CHECK(left == 0);
        k.Died();
        CHECK(k.lost && k.pool == 0);
        // Treants on the heroic spirit: three for 4 s is 18,000.
        CHECK(SpiritAfter(46000, true, 0, 0, 12) == 28000);
    }

    void TestSource()
    {
        std::string const text = ReadFile(SourceDir() / "boss_celebras_the_cursed_rework.cpp");
        CHECK(!text.empty());
        std::size_t const update = text.find("void UpdateAI(",
            text.find("struct boss_celebras_the_cursed_rework : public"));
        std::size_t const noAssist = text.find("MaraudonRework::NoAssist(me);", update);
        std::size_t const victim = text.find("UpdateVictim()", update);
        CHECK(update != std::string::npos && noAssist != std::string::npos && victim != std::string::npos);
        CHECK(noAssist < victim);
        CHECK(Has(text, "RegisterDungeonReworkCreatureAI(boss_celebras_the_cursed_rework, "
            "MaraudonRework::kInstanceScriptName)"));
        CHECK(Has(text, "MaraudonTest::RegisterBoss(kKey, TestCommands())"));
        CHECK(Has(text, "BossAI(creature, SLOT_CELEBRAS), _arena(ArenaFor(SLOT_CELEBRAS), LeashOptions(kKey))"));
        CHECK(Has(text, "options.bossStateId = SLOT_CELEBRAS;"));
        CHECK(Has(text, "OnBossPull(me, kKey"));
        CHECK(Has(text, "void AddSC_boss_celebras_the_cursed_rework()"));

        // The add scripts (bound by the DT file: lib/test_mara_npcs.py keeps the two sets equal).
        for (char const* name : { "npc_corrupt_force_rework", "npc_spirit_of_celebras_rework",
            "npc_shade_of_the_curse_rework" })
            CHECK(Has(text, std::string("RegisterDungeonReworkCreatureAI(") + name
                + ", MaraudonRework::kInstanceScriptName)"));
        // The treant's NoAssist comes before its UpdateVictim (rule 29).
        std::size_t const tUpdate = text.find("void UpdateAI(", text.find("struct npc_corrupt_force_rework"));
        std::size_t const tNoAssist = text.find("MaraudonRework::NoAssist(me);", tUpdate);
        std::size_t const tVictim = text.find("UpdateVictim()", tUpdate);
        CHECK(tUpdate != std::string::npos && tNoAssist < tVictim);
        // The channels: triggered for the lockout, still kickable; the Shade's and the body's ends reach the boss.
        CHECK(Has(text, "TriggerCastFlags constexpr kChannelCastFlags = TRIGGERED_IGNORE_GCD;"));
        CHECK(Has(text, "me->CastSpell(spirit, SPELL_TWISTED, kChannelCastFlags)"));
        CHECK(Has(text, "me->CastSpell(spirit, SPELL_SHADE_TWISTED, kChannelCastFlags)"));
        CHECK(Has(text, "void OnChannelFinished(SpellInfo const* spell) override"));
        // Rule 30: the scripted hits on the friendly spirit skip combat.
        CHECK(Has(text, "SPELL_SCHOOL_MASK_NORMAL, nullptr, false, false, nullptr, true);"));
        CHECK(Has(text, "SPELL_SCHOOL_MASK_NATURE, nullptr, false, false, nullptr, true);"));
        // Section 10 #26 A: the circle is the healer's only.
        CHECK(Has(text, "healer.roles = BossMechanics::Role::Healer;"));
        CHECK(Has(text, ".Tag(TAG_KEEPER)"));
        // Section 10 #25 A: no kneel; the instance summons the Redeemed, never D5.
        CHECK(!Has(text, "68442"));
        CHECK(!Has(text, "SummonCreature(13716") && !Has(text, "NPC_CELEBRAS_REDEEMED"));
        // The burn never kills (BurnAmount), applied as a health change.
        CHECK(Has(text, "BurnAmount(me->GetMaxHealth(), me->GetHealth())"));
        // Rule 47: full health on reset and evade.
        CHECK(Has(text, "me->SetFullHealth();    // rule 47 (RB-71)"));
    }
}

int main()
{
    TestSliceAndTags();
    TestEntryAndKey();
    TestHealth();
    TestTune();
    TestCycleClock();
    TestRise();
    TestBurnAndVigor();
    TestNormalArithmetic();
    TestHeroicPool();
    TestSource();
    return Report("mara_celebras_test");
}
