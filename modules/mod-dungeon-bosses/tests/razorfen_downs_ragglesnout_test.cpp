// Host tests for RagglesnoutLogic.h and boss_ragglesnout_rework.cpp (D5, Ragglesnout, the rare; the stub WP-S0
// pre-wired, handoff section 3.2): the spell slice and the tag block, the entry and the key, the health against the
// HealthModifier, and the stub's source rules (NoAssist before UpdateVictim, the arena guard, the registration). D5
// adds the Tune pins (the build spec's numbers), the beats, the Heal gate, the heroic chain, the rule 20 numbers and
// the engine source's rules (one Cleanup, the bars through the latch, the mark an emote and never a bar).
#include "../src/RazorfenDowns/RagglesnoutLogic.h"
#include "check.h"
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

using namespace Ragglesnout;
namespace R = RazorfenDownsRework;

namespace
{
    std::filesystem::path SourceDir()
    {
        return std::filesystem::path(__FILE__).parent_path().parent_path() / "src" / "RazorfenDowns";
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

    void TestSliceAndTags()
    {
        CHECK(kSpellSlice.first == 221880 && kSpellSlice.last == 221899);
        CHECK(R::kSpellsReservation.Contains(kSpellSlice.first) && R::kSpellsReservation.Contains(kSpellSlice.last));
        CHECK(kSpellsUsed <= kSpellSlice.Size());
        CHECK(kTagBlock.first == 1140 && kTagBlock.last == 1149);
        CHECK(R::kDrillTagBlock.Contains(kTagBlock.first) && R::kDrillTagBlock.Contains(kTagBlock.last));
        CHECK(R::kDrillTagsRagglesnout.first == kTagBlock.first && R::kDrillTagsRagglesnout.last == kTagBlock.last);
        CHECK(Tune::kWarnFloorMs >= 1500);
    }

    void TestEntryAndKey()
    {
        CHECK(std::string(kKey) == R::kRagglesnoutKey);
        CHECK(kEntry == 7354);
    }

    void TestHealth()
    {
        // Built health = ceil(basehp0 x HealthModifier): within 5 of the section 3.6 normal number.
        double const built = std::ceil(double(R::kBaseHealthMage37) * double(R::HealthModifier::kRagglesnout) - 1e-6);
        CHECK(built >= double(R::Health::kRagglesnout.normal));
        CHECK(built <= double(R::Health::kRagglesnout.normal) + 5.0);
        CHECK(Tune::kHealth.normal == R::Health::kRagglesnout.normal);
        CHECK(Tune::kHealth.heroic == R::Health::kRagglesnout.heroic);
    }

    void TestTune()
    {
        // The build spec S:787-802 and ruling 21.
        CHECK(Tune::kDominateFirstMs == 10000 && Tune::kDominateEveryMs == 20000);
        CHECK(Tune::kMarkWarnMs == 3000 && Tune::kSeizeMs == 2000 && Tune::kBurstYd == 8.f);
        CHECK(Tune::kBurstPct.normal == 40.f && Tune::kBurstPct.heroic == 60.f);
        CHECK(Tune::kMarks.normal == 1 && Tune::kMarks.heroic == 2);
        CHECK(Tune::kMarkAuraMs > Tune::kMarkWarnMs);
        CHECK(Tune::kHealBelowPct == 40.f && Tune::kHealEveryMs == 15000 && Tune::kHealCastMs == 3000);
        CHECK(Tune::kHealPct.normal == 10.f && Tune::kHealPct.heroic == 20.f);
        CHECK(Tune::kBoltFirstMs == 2000 && Tune::kBoltEveryMs == 3500 && Tune::kBoltCastMs == 3000);
        CHECK(Tune::kBoltPct.normal == 15.f && Tune::kBoltPct.heroic == 25.f);
        CHECK(Tune::kPainFirstMs == 8000 && Tune::kPainEveryMs == 15000 && Tune::kPainDurationMs == 18000);
        CHECK(Tune::kPainTickMs == 3000 && Tune::kPainPct.normal == 2.f && Tune::kPainPct.heroic == 4.f);
        // Heroic is never softer than normal, on every value (hard-mode rule, the heroic to eleven).
        CHECK(Tune::kBurstPct.heroic >= Tune::kBurstPct.normal && Tune::kHealPct.heroic >= Tune::kHealPct.normal);
        CHECK(Tune::kBoltPct.heroic >= Tune::kBoltPct.normal && Tune::kPainPct.heroic >= Tune::kPainPct.normal);
        // The lists: the Heal is the first kick, the mark the first dispel.
        CHECK(Tune::kHealKickPriority.normal > Tune::kBoltKickPriority);
        CHECK(Tune::kHealKickPriority.heroic > Tune::kBoltKickPriority);
        CHECK(Tune::kMarkDispelPriority > Tune::kPainDispelPriority);
        // The tags and the spells are distinct.
        CHECK(TAG_RG_DOMINATE != TAG_RG_HEAL_BAR && TAG_RG_HEAL_BAR != TAG_RG_BOLT_BAR);
        CHECK(kTextCount == 1 && EMOTE_RG_MARK == 0);
    }

    void TestBeats()
    {
        CHECK(NextBeat(10000, 10000, 20000) == 30000);
        CHECK(NextBeat(10000, 10050, 20000) == 30000);
        CHECK(NextBeat(10000, 25000, 20000) == 35000);      // late: now + period / 2
        CHECK(NextBeat(2000, 2000, 3500) == 5500);
        CHECK(NextBeat(8000, 8000, 15000) == 23000);
        // Never starved, never in the past.
        for (std::uint64_t now = 0; now < 120000; now += 997)
            CHECK(NextBeat(now / 2, now, 3500) > now);
    }

    void TestHealGate()
    {
        CHECK(HealWanted(39.f, 20000, 0));
        CHECK(!HealWanted(40.f, 20000, 0));         // only below 40%
        CHECK(!HealWanted(60.f, 20000, 0));
        CHECK(!HealWanted(10.f, 14999, 15000));     // its own 15 s
        CHECK(HealWanted(10.f, 15000, 15000));
    }

    void TestChain()
    {
        std::vector<BurstHit> hits;
        auto add = [&](std::uint64_t id, bool tank, bool alive, bool busy)
        {
            BurstHit hit;
            hit.id = id;
            hit.tank = tank;
            hit.alive = alive;
            hit.busy = busy;
            hits.push_back(hit);
        };
        add(1, true, true, false);      // the tank: exempt
        add(2, false, true, false);
        add(3, false, false, false);    // dead
        add(4, false, true, true);      // marked or seized already
        add(5, false, true, false);
        add(2, false, true, false);     // a duplicate
        std::vector<std::uint64_t> const heroic = ChainMarks(true, hits);
        CHECK(heroic.size() == 2 && heroic[0] == 2 && heroic[1] == 5);
        CHECK(ChainMarks(false, hits).empty());     // normal: a burst marks no one
        CHECK(ChainMarks(true, {}).empty());
        // No cap: every player a burst hits is marked next.
        std::vector<BurstHit> many;
        for (std::uint64_t id = 10; id < 50; ++id)
        {
            BurstHit hit;
            hit.id = id;
            many.push_back(hit);
        }
        CHECK(ChainMarks(true, many).size() == 40);
    }

    // Rule 20: the heroic timeline, against the 2,220 group on the heroic basis (600 per DPS bot, 85% uptime) and the
    // 275,000 health. The unkicked Heal is the one number that decides the fight, so kicks are required.
    void TestRule20()
    {
        double const groupDps = 2220.0;
        double const effective = groupDps * 0.8;                       // about 1,776
        double const heroicHealth = double(Tune::kHealth.heroic);
        double const killSeconds = heroicHealth / effective;
        CHECK(killSeconds > 150.0 && killSeconds < 160.0);              // about 155 s
        double const belowSeconds = (heroicHealth * Tune::kHealBelowPct / 100.0) / effective;
        CHECK(belowSeconds > 58.0 && belowSeconds < 66.0);              // about 62 s below 40%
        double const heal = heroicHealth * Tune::kHealPct.heroic / 100.0;
        CHECK(heal == 55000.0);
        double const healPerSecond = heal / (double(Tune::kHealEveryMs) / 1000.0);
        CHECK(healPerSecond > effective);                               // unkicked, it outheals the group: kick it
        double const normalHeal = double(Tune::kHealth.normal) * Tune::kHealPct.normal / 100.0;
        CHECK(normalHeal / (double(Tune::kHealEveryMs) / 1000.0) < 600.0);      // normal: a nuisance, not a wall
        // The heroic timeline sums: the pull's first marks land at 10 s + 3 s, the heal window opens at 60% (about
        // 62 s of a 155 s kill), so the fight sees at least three Dominate beats and two Heal casts.
        double const healWindowOpens = killSeconds - belowSeconds;
        int beats = 0;
        for (double t = double(Tune::kDominateFirstMs) / 1000.0; t < killSeconds;
            t += double(Tune::kDominateEveryMs) / 1000.0)
            ++beats;
        CHECK(beats >= 6 && beats <= 8);
        CHECK(healWindowOpens > 85.0 && healWindowOpens < 100.0);
    }

    void TestSource()
    {
        std::string const text = ReadFile(SourceDir() / "boss_ragglesnout_rework.cpp");
        CHECK(!text.empty());
        std::size_t const update = text.find("void UpdateAI(", text.find("struct boss_ragglesnout_rework : public"));
        std::size_t const noAssist = text.find("RazorfenDownsRework::NoAssist(me);", update);
        std::size_t const victim = text.find("UpdateVictim()", update);
        CHECK(update != std::string::npos && noAssist != std::string::npos && victim != std::string::npos);
        CHECK(noAssist < victim);
        CHECK(Has(text, "RegisterDungeonReworkCreatureAI(boss_ragglesnout_rework, "
            "RazorfenDownsRework::kInstanceScriptName)"));
        CHECK(Has(text, "RazorfenDownsTest::RegisterBoss(kKey, TestCommands())"));
        CHECK(Has(text, "_arena(RagglesnoutArena(), LeashOptions(kKey))"));
        CHECK(Has(text, "OnBossPull(me, kKey"));
        CHECK(Has(text, "void AddSC_boss_ragglesnout_rework()"));
        // The absent roll is held from his Reset too (the instance despawns him at create; its watch backs it up).
        CHECK(Has(text, "RareDespawnNow(instance->GetData(DATA_RAGGLESNOUT_ROLL), me->IsAlive(), me->IsInCombat())"));
        CHECK(!Has(text, "BossAI"));      // no slot

        // D5's engine rules.
        // The two bars go through one latch (rule 86); the mark and Pain are triggered, never a bar (rule 124).
        CHECK(Has(text, "_bars.Start(me, me, kHealBar, &pct)"));
        CHECK(Has(text, "_bars.Start(me, victim, kBoltBar, &amount)"));
        CHECK(Has(text, "me->CastSpell(p, SPELL_RG_MARK, true)"));
        CHECK(Has(text, "me->CastSpell(target, SPELL_RG_PAIN, true)"));
        // The ring is a SelfTrigger Spread on the mark (a dispel drops the carrier).
        CHECK(Has(text, ".SelfTrigger(SPELL_RG_MARK, 1)"));
        CHECK(Has(text, ".Weakened()"));
        CHECK(Has(text, ".Within(BoundsOf(RagglesnoutArena()))"));
        // The tank is never marked (the pick is non-tank) and Pain may hit him.
        CHECK(Has(text, "rule.nonTank = true;"));
        CHECK(Has(text, "RandomPlayerRule()"));
        // One Cleanup (RB-1), called from reset, engage, evade and death; the full health at reset and evade (RB-47).
        CHECK(Has(text, "void Cleanup()"));
        std::size_t calls = 0;
        for (std::size_t at = text.find("Cleanup();"); at != std::string::npos; at = text.find("Cleanup();", at + 1))
            ++calls;
        CHECK(calls >= 4);
        std::size_t fullHealth = 0;
        for (std::size_t at = text.find("SetFullHealth();"); at != std::string::npos;
            at = text.find("SetFullHealth();", at + 1))
            ++fullHealth;
        CHECK(fullHealth >= 2);
        // The registry callbacks hold the map and the guid only (never a Unit*).
        CHECK(Has(text, "Map* map = me->GetMap();"));
        // Rule 15: nobody to pick, again in 1 s.
        CHECK(Has(text, "Tune::kPickRetryMs"));
        // The mark is an emote, never a cast bar; no British spelling of the word (LESSONS N21).
        CHECK(Has(text, "Talk(EMOTE_RG_MARK, p)"));
        CHECK(!Has(text, std::string("cance") + "lled"));
        // `.dbtest rfd ragglesnout` has every mechanic.
        for (char const* sub : { "\"info\"", "\"state\"", "\"dominate\"", "\"chain\"", "\"pain\"", "\"heal\"",
            "\"bolt\"" })
            CHECK(Has(text, std::string("{ ") + sub));
    }
}

int main()
{
    TestSliceAndTags();
    TestEntryAndKey();
    TestHealth();
    TestTune();
    TestBeats();
    TestHealGate();
    TestChain();
    TestRule20();
    TestSource();
    return Report("razorfen_downs_ragglesnout_test");
}
