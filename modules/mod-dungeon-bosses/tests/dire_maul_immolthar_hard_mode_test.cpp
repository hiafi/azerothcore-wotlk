// Host tests for Dire Maul D9H, Chain Him Yourselves (ImmoltharHardModeLogic.h): the numbers against the spec's hard
// mode (IM9 Forge the Chain 12% a second for 5 s; two Summoners a snapped chain, nine chains; IM10 growth every 10 s;
// the bots' pick at a count of 3), the ids inside the D9H slices and D9's creature range, the drill tag of G1-W's row
// 9, the supply (reserved chains, the last snap, an odd ring), the snap emote's count, the bots' pick (threshold,
// highest count, the tie order, one at a time, never past the chains left), the spec's checks (a part never bound
// reaches 12; a whole fight of bot forges: nine chains, peaks of 3 or 4, No One Left at the end of the supply), rule 18
// numbers; plus source checks on immolthar_hard_mode.cpp (the factory and the `.dbtest` key, the gaze excluded from
// the bots' Soak, queue-only callbacks, Summon only through the fight, no cooldown API, no loot or credit writes, no
// East or North state) and that D9's files name no D9H id.
#include "DireMaulKitLogic.h"
#include "DireMaulRework.h"
#include "ImmoltharHardModeLogic.h"
#include "ImmoltharLogic.h"
#include "check.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

using namespace DireMaulChains;
namespace IM = DireMaulImmolthar;

namespace
{
    std::string ReadFile(std::filesystem::path const& path)
    {
        std::ifstream in(path);
        std::stringstream ss;
        ss << in.rdbuf();
        return ss.str();
    }

    std::filesystem::path DireMaulSrc()
    {
        return std::filesystem::path(__FILE__).parent_path().parent_path() / "src" / "DireMaul";
    }

    bool Near(float a, float b, float eps = 0.01f)
    {
        return std::fabs(a - b) <= eps;
    }

    bool Has(std::string const& text, std::string const& needle)
    {
        return text.find(needle) != std::string::npos;
    }

    PylonViews AllOpen()
    {
        PylonViews v{};
        for (PylonView& p : v)
            p = { true, true, false };
        return v;
    }

    // ---- the numbers (spec "Hard mode", Build spec HM column IM9, IM10) --------------------------------------------

    void TestNumbers()
    {
        CHECK(Near(Tune::kForgeBurnPct, 12.f) && Tune::kForgeBurnTickMs == 1000 && Tune::kForgeMs == 5000);
        CHECK(Near(ForgeBurnTotalPct(), 60.f));
        CHECK(Tune::kSummonersAtPull == 18 && Tune::kSummonersPerSnap == 2 && Tune::kChainsInFight == 9);
        CHECK(Tune::kNoOneLeftGrowthMs == 10000);
        CHECK(Tune::kNameAtCount == 3 && Tune::kBotNamedMax == 1);
        // The kit's forge values are the ones the package reads.
        CHECK(Tune::kForgeMs == DireMaulRework::kForgeDwellMs);
        CHECK(Near(Tune::kForgeUseRangeYd, DireMaulRework::kForgeUseRangeYd));
        CHECK(Near(Tune::kForgeBotRadiusYd, DireMaulRework::kForgeRadiusYd));
        // D9's hard mode column the package stands on (ImmoltharLogic.h, D9's: read only).
        CHECK(IM::Tune::kHardModeGrowthMs == 17000);                                        // R7 (15 s, R1 B 18)
        CHECK(IM::Tune::kHmChainHoldMs == 20000 && IM::Tune::kHmPartReturnCount == 1);      // R7 (30 s, R1 B 60)
        CHECK(Near(IM::Tune::kSnapPct(IM::Tier::HardMode), 70.f));
        CHECK(IM::Tune::kBossHealth(IM::Tier::HardMode) == 630000);                       // R7 (650,000, R1 B 360,000)
        CHECK(IM::Tune::kEyeHealth(IM::Tier::HardMode) == 6000);
        CHECK(Near(IM::Tune::kPortalPct(IM::Tier::HardMode), 80.f));
        CHECK(Near(IM::Tune::kTramplePct(IM::Tier::HardMode), 90.f));
        CHECK(IM::HardModePullCounts() == (Counts{ 1, 1, 1, 1, 1 }));
        // Hard mode at least heroic (shared rule): No One Left grows faster than the heroic's loose phase.
        CHECK(Tune::kNoOneLeftGrowthMs < IM::Tune::kHeroicLooseGrowthMs);
        CHECK(IM::Tune::kHardModeGrowthMs < IM::Tune::kHeroicLooseGrowthMs);
    }

    // ---- ids and tags ----------------------------------------------------------------------------------------------

    void TestIds()
    {
        CHECK(kSpellsChainHim.first == 217900 && kSpellsChainHim.last == 217959);
        CHECK(SPELL_FORGE_BURN == 217900 && SPELL_FORGE_HEAT == 217901 && kSpellsUsed == 2);
        CHECK(kSpellsChainHim.Contains(SPELL_FORGE_BURN) && kSpellsChainHim.Contains(SPELL_FORGE_HEAT));
        CHECK(!DireMaulRework::kSpellsImmolthar.Contains(SPELL_FORGE_BURN));
        // Creatures 301680-301689 are D9 / D9H's (handoff section 3.3); D9 took 301680-301681.
        CHECK(NPC_FORGE_HEAT == 301682);
        CHECK(uint32_t(NPC_FORGE_HEAT) != uint32_t(IM::NPC_PYLON_TRIGGER));
        CHECK(uint32_t(NPC_FORGE_HEAT) != uint32_t(IM::NPC_EYE));
        CHECK(NPC_FORGE_HEAT >= 301680 && NPC_FORGE_HEAT <= 301689);
        CHECK(NPC_FORGE_HEAT != DireMaulRework::NPC_KIT_DWELL_POINT);
        // G1-W row 9: the forge's Soak is 544 (D9's constant); 549 stays free.
        CHECK(kTagForge == 544 && kTagForge == IM::kTagForge);
        CHECK(IM::kTagPulse == 548);
    }

    // ---- the supply -------------------------------------------------------------------------------------------------

    void TestSupply()
    {
        // A full ring: nine chains, each forge reserving two Summoners.
        CHECK(ChainsLeft(18, 0) == 9);
        CHECK(ChainsLeft(18, 5) == 4);
        CHECK(ChainsLeft(16, 4) == 4);      // a snap: two fewer Summoners, one fewer chain, the same left
        CHECK(ChainsLeft(2, 1) == 0);
        CHECK(ChainsLeft(2, 0) == 1);
        CHECK(ChainsLeft(0, 0) == 0);
        CHECK(ChainsLeft(4, 3) == 0);       // never negative
        CHECK(ChainsLeft(17, 0) == 8);      // an odd ring: the odd one never buys a chain
        CHECK(!NoOneLeft(18, 0) && !NoOneLeft(2, 1) && !NoOneLeft(2, 0));
        CHECK(NoOneLeft(0, 0) && NoOneLeft(1, 0));

        // The ninth snap spends the supply; the yell comes before the kill.
        SnapSupply s = OnSnap(2, 0);
        CHECK(s.kill == 2 && s.left == 0 && s.spent);
        s = OnSnap(18, 4);
        CHECK(s.kill == 2 && s.left == 16 && !s.spent);
        s = OnSnap(4, 1);
        CHECK(s.kill == 2 && s.left == 2 && !s.spent);
        s = OnSnap(3, 0);
        CHECK(s.kill == 2 && s.left == 1 && s.spent);  // the odd one goes at No One Left
        s = OnSnap(1, 0);
        CHECK(s.kill == 1 && s.left == 0 && s.spent);
        s = OnSnap(0, 0);
        CHECK(s.kill == 0 && s.spent);

        // Every forge of a full ring, with chains held up to five at once, ends in exactly nine snaps.
        uint32_t alive = 18, on = 0, forges = 0, snaps = 0;
        bool spent = false;
        for (int step = 0; step < 100 && !spent; ++step)
        {
            while (on < kPartCount && ChainsLeft(alive, on))
            {
                ++on;
                ++forges;
            }
            SnapSupply const snap = OnSnap(alive, --on);
            alive = snap.left;
            ++snaps;
            spent = snap.spent;
        }
        CHECK(spent && forges == 9 && snaps == 9 && alive == 0 && on == 0);
    }

    void TestEmote()
    {
        CHECK(SnapEmote(16) == "%s tears the chain free. 16 Summoners remain.");
        CHECK(SnapEmote(2) == "%s tears the chain free. 2 Summoners remain.");
        CHECK(SnapEmote(1) == "%s tears the chain free. 1 Summoner remains.");
        CHECK(SnapEmote(0) == "%s tears the chain free. No Summoners remain.");
        CHECK(SnapEmote(16).find("%s") == 0);
    }

    // ---- the bots' pick --------------------------------------------------------------------------------------------

    void TestPick()
    {
        PylonViews v = AllOpen();
        // Under the threshold: nothing.
        CHECK(!PylonToName(Counts{ 2, 2, 2, 2, 2 }, v, 9, 0));
        CHECK(!PylonToName(Counts{ 1, 1, 1, 1, 1 }, v, 9, 0));
        // At 3: named.
        CHECK(PylonToName(Counts{ 1, 3, 1, 1, 1 }, v, 9, 0) == std::optional<uint32_t>(1));
        // The highest count first.
        CHECK(PylonToName(Counts{ 3, 4, 3, 5, 3 }, v, 9, 0) == std::optional<uint32_t>(3));
        // Ties: Sight, Gate, Limbs, Rage, Maw.
        CHECK(PylonToName(Counts{ 3, 3, 3, 3, 3 }, v, 9, 0) == std::optional<uint32_t>(0));
        CHECK(PylonToName(Counts{ 0, 3, 3, 3, 3 }, v, 9, 0) == std::optional<uint32_t>(2));
        CHECK(PylonToName(Counts{ 0, 3, 0, 3, 3 }, v, 9, 0) == std::optional<uint32_t>(3));
        CHECK(PylonToName(Counts{ 0, 3, 0, 0, 3 }, v, 9, 0) == std::optional<uint32_t>(4));
        CHECK(NameRank(Part::Sight) == 0 && NameRank(Part::Maw) == 4);
        // One at a time.
        CHECK(!PylonToName(Counts{ 3, 3, 3, 3, 3 }, v, 9, 1));
        // Never past the chains left.
        CHECK(!PylonToName(Counts{ 3, 3, 3, 3, 3 }, v, 0, 0));
        // A bound part (count 0, pylon lit) is never named; a closed job or a named one neither.
        v[0].dark = false;
        v[1].open = false;
        v[2].named = true;
        CHECK(PylonToName(Counts{ 5, 5, 5, 3, 3 }, v, 9, 0) == std::optional<uint32_t>(3));
    }

    // ---- the spec's checks: a whole fight of bot forges -------------------------------------------------------------

    struct SimResult
    {
        uint32_t forges = 0;
        uint32_t snaps = 0;
        uint32_t peak = 0;
        uint32_t noOneLeftS = 0;
        uint32_t boundS = 0;    // part-seconds bound
    };

    // Second by second from the pull: growth every 17 s (every 10 s after No One Left), the bots name one pylon at a
    // count of 3 and forge it `forgeS` later (walk + the 5 s dwell), D9 holds it 20 s, strains 3 s and snaps it (the
    // part back at 1, two Summoners), until No One Left. Returns the counts' peak before No One Left.
    SimResult SimulateBots(uint32_t forgeS, uint32_t seconds)
    {
        SimResult r;
        Counts counts = IM::HardModePullCounts();
        std::array<int32_t, kPartCount> snapAt{ -1, -1, -1, -1, -1 };
        uint32_t alive = Tune::kSummonersAtPull;
        int32_t namedPylon = -1;
        uint32_t forgeAt = 0;
        uint32_t growthMs = IM::Tune::kHardModeGrowthMs;
        uint32_t nextGrowth = growthMs / 1000;
        bool spent = false;
        for (uint32_t t = 1; t <= seconds; ++t)
        {
            uint32_t on = 0;
            for (int32_t at : snapAt)
                on += at >= 0 ? 1 : 0;
            r.boundS += on;
            for (uint32_t i = 0; i < kPartCount; ++i)
                if (snapAt[i] >= 0 && uint32_t(snapAt[i]) == t)
                {
                    snapAt[i] = -1;
                    counts[i] = IM::Tune::kHmPartReturnCount;
                    --on;
                    SnapSupply const s = OnSnap(alive, on);
                    alive = s.left;
                    ++r.snaps;
                    if (s.spent && !spent)
                    {
                        spent = true;
                        r.noOneLeftS = t;
                        growthMs = Tune::kNoOneLeftGrowthMs;
                        nextGrowth = t + growthMs / 1000;
                    }
                }
            if (t == nextGrowth)
            {
                IM::Grow(counts);
                nextGrowth = t + growthMs / 1000;
            }
            if (!spent)
                for (uint32_t n : counts)
                    r.peak = std::max(r.peak, n);
            if (namedPylon >= 0 && t >= forgeAt)
            {
                if (ChainsLeft(alive, on))
                {
                    counts[namedPylon] = 0;
                    snapAt[namedPylon] = int32_t(t + (IM::Tune::kHmChainHoldMs + IM::Tune::kStrainMs) / 1000);
                    ++r.forges;
                    ++on;
                }
                namedPylon = -1;
            }
            if (namedPylon < 0 && !spent)
            {
                PylonViews v{};
                for (uint32_t i = 0; i < kPartCount; ++i)
                    v[i] = { snapAt[i] < 0, snapAt[i] < 0, false };
                if (std::optional<uint32_t> const pick = PylonToName(counts, v, ChainsLeft(alive, on), 0))
                {
                    namedPylon = int32_t(*pick);
                    forgeAt = t + forgeS;
                }
            }
        }
        return r;
    }

    void TestSpecChecks()
    {
        // "With none it reaches 12" (about 3.1 min at a rise every 17 s, R7).
        CHECK(UnboundCount(187) == 12 && UnboundCount(186) == 11);
        CHECK(UnboundCount(0) == 1 && UnboundCount(17) == 2 && UnboundCount(34) == 3);
        // A bot forge 8 s after the naming (a 3 s walk plus the 5 s dwell).
        SimResult const r = SimulateBots(8, 400);
        std::printf("bot sim (forge 8 s after naming): forges=%u snaps=%u peak=%u no-one-left=%us bound=%us\n",
            r.forges, r.snaps, r.peak, r.noOneLeftS, r.boundS);
        CHECK(r.forges == Tune::kChainsInFight);
        CHECK(r.snaps == Tune::kChainsInFight);
        CHECK(r.noOneLeftS > 0);
        // "A part peaks at a count of 3 or 4" while the supply lasts (one channel at a time); R7's 20 s holds let a
        // loose part climb one more (host sim: 5).
        CHECK(r.peak >= 3 && r.peak <= 5);
        // R7: the supply ends about 150 s in (the spec's group kills at about 173 s; see TestRule18).
        CHECK(r.noOneLeftS >= 140 && r.noOneLeftS <= 160);
        // About 9 x 23 s of a part bound (the 20 s hold and the 3 s strain).
        CHECK(r.boundS >= 9 * 20 && r.boundS <= 9 * 24);
        // Faster forges spend the supply sooner.
        SimResult const fast = SimulateBots(5, 400);
        CHECK(fast.forges == 9 && fast.noOneLeftS <= r.noOneLeftS);
    }

    // ---- rule 18 numbers -------------------------------------------------------------------------------------------

    void TestRule18()
    {
        // Spec: a group 5,550 x 0.85 = 4,720, less 700 (Eyes) and 375 (nine channels): about 3,650 net. The spec's
        // 650,000 (growth 15 s, hold 30 s) was about 178 s for it with No One Left at about 162 s (a 16 s finale);
        // R1 B's 360,000 was about 99 s and never reached No One Left. R7 (human-armed, exempt from the bot rule):
        // 630,000 at growth 17 s and hold 20 s is about 173 s, No One Left about 150 s: a 20-30 s finale.
        float const net = 5550.f * 0.85f - 700.f - 375.f;
        CHECK(Near(net, 3642.5f, 0.5f));
        uint32_t const hp = IM::Tune::kBossHealth(IM::Tier::HardMode);
        float const spec = IM::SecondsToBurn(hp, net, 1.f);
        CHECK(spec > 170.f && spec < 176.f);
        CHECK(spec < IM::SecondsToBurn(650000, net, 1.f));                  // a little shorter than the original
        SimResult const r = SimulateBots(8, 400);
        float const finale = spec - float(r.noOneLeftS);
        CHECK(finale >= 20.f && finale <= 30.f);
        // A group forging a second faster or slower still reaches No One Left with a finale.
        CHECK(spec - float(SimulateBots(7, 400).noOneLeftS) >= 20.f);
        CHECK(spec - float(SimulateBots(9, 400).noOneLeftS) >= 15.f);
        // Bots (half the net) are not sized for it (bots never arm a hard mode): about 346 s, No One Left most of it.
        float const bots = IM::SecondsToBurn(hp, net / 2.f, 1.f);
        CHECK(bots > 340.f && bots < 350.f);
        CHECK(hp >= IM::Tune::kBossHealth(IM::Tier::Heroic));
        CHECK(hp < 650000u && hp % 10000u == 0u);
        // The nine channels cost 9 x 60% of a player's health in healing.
        CHECK(Near(ForgeBurnTotalPct() * float(Tune::kChainsInFight), 540.f));
    }

    // ---- the source ------------------------------------------------------------------------------------------------

    void TestSource()
    {
        std::string const cpp = ReadFile(DireMaulSrc() / "immolthar_hard_mode.cpp");
        CHECK(!cpp.empty());
        CHECK(Has(cpp, "void AddSC_immolthar_hard_mode()"));
        CHECK(Has(cpp, "DireMaulImmolthar::RegisterImmoltharHardMode("));
        CHECK(Has(cpp, "DireMaulTest::RegisterBoss(\"chains\""));
        CHECK(Has(cpp, "!fight.Heroic() || !fight.HardMode()"));
        // The kit's job: the Forge spec, the gaze excluded from the bots' Soak, the drill tag.
        CHECK(Has(cpp, "DireMaulRework::ForgeJob(\"immolthar\""));
        CHECK(Has(cpp, "spec.who.excludeAuras.push_back(DireMaulImmolthar::SPELL_GAZE)"));
        CHECK(Has(cpp, "spec.tag = kTagForge"));
        CHECK(Has(cpp, "_jobs.NameForBots("));
        CHECK(Has(cpp, "_jobs.Clear(boss)"));
        // D9's hooks for the supply and IM10.
        CHECK(Has(cpp, "fight.ForgeChain("));
        CHECK(Has(cpp, "fight.KillSummoners("));
        CHECK(Has(cpp, "fight.SummonerSay(DireMaulImmolthar::YELL_SUMMONER_SPENT)"));
        CHECK(Has(cpp, "fight.SetPylonState(i, PylonStatus::Shattered)"));
        CHECK(Has(cpp, "fight.SetGrowthPeriod(Tune::kNoOneLeftGrowthMs)"));
        CHECK(Has(cpp, "fight.BossEmote(SnapEmote("));
        CHECK(Has(cpp, "SPELL_FORGE_BURN"));
        CHECK(Has(cpp, "fight.RefFlatOn("));
        // The pull yell is D9's (group 2): the package never says it.
        CHECK(!Has(cpp, "YELL_SUMMONER_HM_PULL"));
        // The kit's onDone only queues (rule 11): a weak queue, taken after the jobs' Update.
        CHECK(Has(cpp, "std::weak_ptr<ForgedQueue>"));
        CHECK(cpp.find("_jobs.Update(boss, diff);") < cpp.find("TakeForged(fight);\n            _pollMs"));
        // Units through the fight's Summon (D9 despawns them), never a raw summon.
        CHECK(!Has(cpp, "SummonCreature("));
        CHECK(!Has(cpp, "SummonGameObject("));
        // The cooldown API (the upstream SpellHistory change).
        for (char const* api : { "HasSpellCooldown", "AddSpellCooldown", "RemoveSpellCooldown", "ModifySpellCooldown",
                 "GetSpellCooldownDelay", "_AddCreatureSpellCooldown", "RemoveAllSpellCooldown",
                 "ProhibitSpellSchool", "GetSpellCooldownMap" })
            CHECK(!Has(cpp, api));
        // Loot and the kill slot are the instance's (section 3.7): the package never writes them.
        for (char const* write : { "SetData(", "SetBossState(", "DATA_HARD_MODE", "LootMode", "loot", "KilledMonster",
                 "RewardPlayerAndGroupAtEvent" })
            CHECK(!Has(cpp, write));
        // Wings apart: no East or North state.
        for (char const* other : { "SECTION_EAST", "SECTION_NORTH", "Alzzin", "Gordok", "Favor" })
            CHECK(!Has(cpp, other));

        // D9's files are D9's: they name no D9H id.
        for (char const* file : { "boss_immolthar_rework.cpp", "ImmoltharLogic.h", "ImmoltharFight.h" })
        {
            std::string const d9 = ReadFile(DireMaulSrc() / file);
            CHECK(!d9.empty());
            CHECK(!Has(d9, "ImmoltharHardModeLogic.h"));
            CHECK(!Has(d9, "217900") && !Has(d9, "NPC_FORGE_HEAT") && !Has(d9, "SPELL_FORGE_BURN"));
        }
    }
}

int main()
{
    TestNumbers();
    TestIds();
    TestSupply();
    TestEmote();
    TestPick();
    TestSpecChecks();
    TestRule18();
    TestSource();
    return Report("dire_maul_immolthar_hard_mode_test");
}
