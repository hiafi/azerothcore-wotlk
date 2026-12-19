// Host tests for MorphazHazzasLogic.h and boss_morphaz_hazzas_rework.cpp (D3, Morphaz and Hazzas): the spell slice,
// the tag block and the creature slice, the entry and the key, the health, the numbers of the build spec, the shell's
// order against the shared pool (FF 14, handoff 10 #10), Nightmare's Fury and the burst it grows (rule 148: 52%, 68%,
// 84%), the heal cap, the timeline, the fire test, the dream aura against its clock (rule 146, RB-153), rule 20's
// shell sizing, and the source rules (NoAssist before UpdateVictim, the registration, the hooks' order, every end
// path, the map-wide lines, the corpse in phase 1).
#include "../src/SunkenTemple/MorphazHazzasLogic.h"
#include "check.h"
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

using namespace MorphazHazzas;
namespace R = SunkenTempleRework;

namespace
{
    std::filesystem::path SourceDir()
    {
        return std::filesystem::path(__FILE__).parent_path().parent_path() / "src" / "SunkenTemple";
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

    bool Near(float a, float b)
    {
        return std::fabs(a - b) < 0.01f;
    }

    // The body of `name`'s first definition after `from` (to the next line that starts a member at 4 spaces).
    std::string Body(std::string const& text, std::string const& name, std::size_t from = 0)
    {
        std::size_t const at = text.find(name, from);
        if (at == std::string::npos)
            return {};
        std::size_t const end = text.find("\n    }\n", at);
        return text.substr(at, end == std::string::npos ? std::string::npos : end - at);
    }

    void TestSliceAndTags()
    {
        CHECK(kSpellSlice.first == 223760 && kSpellSlice.last == 223859);
        CHECK(R::kSpellsReservation.Contains(kSpellSlice.first) && R::kSpellsReservation.Contains(kSpellSlice.last));
        CHECK(kSpellsUsed <= kSpellSlice.Size());
        CHECK(kTagBlock.first == 1450 && kTagBlock.last == 1469);
        CHECK(R::kDrillTagBlock.Contains(kTagBlock.first) && R::kDrillTagBlock.Contains(kTagBlock.last));
        CHECK(kCreatureSlice.first == 302135 && kCreatureSlice.last == 302144);
        CHECK(R::kCreaturesReservation.Contains(kCreatureSlice.first)
            && R::kCreaturesReservation.Contains(kCreatureSlice.last));
        CHECK(Tune::kWarnFloorMs >= 1500);

        // The ids at their offsets (morphaz_hazzas.py declares the same; lib/test_sunk_morphaz_hazzas.py pins both).
        CHECK(SPELL_DREAMING == 223760 && SPELL_DREAM_OVERLAY == 223761 && SPELL_DREAM_WAKE == 223762);
        CHECK(SPELL_LUCID_DREAMING == 223763 && SPELL_ON_FIRE == 223764 && SPELL_CORRUPTED_BREATH == 223765);
        CHECK(SPELL_CORRUPTED_BREATH_HIT == 223766 && SPELL_CORRUPTED_BREATH_TANK == 223767);
        CHECK(SPELL_ANIMATE_FLAME_HIT == 223768 && SPELL_ANIMATE_FLAME_FIRE == 223769);
        CHECK(SPELL_ANIMATE_FLAME_LOOK == 223770 && SPELL_ETERNAL_SLUMBER == 223771 && SPELL_SLUMBER_SHELL == 223772);
        CHECK(SPELL_SLUMBER_BURST == 223773 && SPELL_FALLING_ROCKS == 223774 && SPELL_SLEEPER_BREATH == 223775);
        CHECK(SPELL_NIGHTMARES_FURY == 223776 && kSpellsUsed == 17);
        CHECK(NPC_ANIMATE_FLAME == 302135);

        // G1-TAGS-READY: 1450-1457 and 1459 (1458 is the drill's portal judge).
        CHECK(TAG_CORRUPTED_BREATH == 1450 && TAG_ANIMATE_FLAME == 1451 && TAG_LUCID_SOAK == 1452);
        CHECK(TAG_FALLING_ROCKS == 1453 && TAG_SHELL == 1454 && TAG_SLUMBER_BURST == 1455);
        CHECK(TAG_NOBODY_AWAKE == 1456 && TAG_SLEEPER_BREATH == 1457 && TAG_FURY_WAKE == 1459);
    }

    void TestEntryAndKey()
    {
        CHECK(kSlotMorphaz == R::SLOT_MORPHAZ && kSlotHazzas == R::SLOT_HAZZAS);
        CHECK(kEntryMorphaz == 5719 && kEntryHazzas == 5722);
        CHECK(std::string(kKey) == R::kKeyPair);
        CHECK(R::NPC_SLEEPING_DREAMER == 302124);
    }

    void TestHealth()
    {
        CHECK(Tune::kPoolHealth.normal == R::Health::kPairPool.normal);
        CHECK(Tune::kPoolHealth.heroic > Tune::kPoolHealth.normal);
        CHECK(Tune::kPoolHealth.normal == 340000 && Tune::kPoolHealth.heroic == 390000);
    }

    // The build spec's table (S:905) and rule 153 (every heroic value at least the normal one).
    void TestNumbers()
    {
        CHECK(Tune::kBreathFirstMs == 5000 && Tune::kBreathEveryMs == 10000 && Tune::kBreathCastMs == 2000);
        CHECK(Near(Tune::kBreathPct.normal, 40.f) && Near(Tune::kBreathPct.heroic, 50.f));
        CHECK(Tune::kFlameFirstMs == 5000 && Tune::kFlameEveryMs == 15000 && Tune::kFlameWarnMs == 2000);
        CHECK(Near(Tune::kFlameRadiusYd, 5.f) && Tune::kFireLifeMs == 40000 && Near(Tune::kFirePct, 5.f));
        CHECK(Near(Tune::kFlamePct.normal, 40.f) && Near(Tune::kFlamePct.heroic, 50.f));
        CHECK(Tune::kLucidFirstMs == 20000 && Tune::kLucidEveryMs == 40000 && Tune::kLucidCastMs == 4000);
        CHECK(Tune::kDreamMs == 15000 && Tune::kDreamBonusPct == 100 && Tune::kLucidSoakCount == 2);
        CHECK(Tune::kLucidLeadMs < Tune::kLucidCastMs);
        CHECK(Tune::kSlumberCastMs == 12000);
        CHECK(Tune::kShell.normal == 13000 && Tune::kShell.heroic == 50000);
        CHECK(Near(Tune::kBurstPct.normal, 50.f) && Near(Tune::kBurstPct.heroic, 40.f));
        CHECK(Near(Tune::kHealPct, 5.f) && Tune::kHealCap.normal == 3 && Tune::kHealCap.heroic == 0);
        CHECK(Tune::kRocksEveryMs == 4000 && Tune::kRocksWarnMs == 2000);
        CHECK(Near(Tune::kRocksPct.normal, 40.f) && Near(Tune::kRocksPct.heroic, 50.f));
        CHECK(Tune::kSleeperEveryMs == 2000 && Near(Tune::kSleeperPct, 10.f));
        CHECK(Tune::kFuryEveryMs == 10000 && Near(Tune::kFuryPct, 10.f));
        // Rule 7: every telegraph at least the floor.
        CHECK(Tune::kBreathCastMs >= Tune::kWarnFloorMs && Tune::kFlameWarnMs >= Tune::kWarnFloorMs);
        CHECK(Tune::kRocksWarnMs >= Tune::kWarnFloorMs && Tune::kLucidCastMs >= Tune::kWarnFloorMs);
        // Rule 153: heroic at least normal (the burst: heroic hits both worlds and grows, first at 52%; the heal
        // cap: none is more).
        CHECK(Tune::kBreathPct.heroic >= Tune::kBreathPct.normal && Tune::kFlamePct.heroic >= Tune::kFlamePct.normal);
        CHECK(Tune::kRocksPct.heroic >= Tune::kRocksPct.normal && Tune::kShell.heroic >= Tune::kShell.normal);
        CHECK(SlumberBurstPct(true, FuryStacksAt(true, SlumberEndMs(0))) >= Tune::kBurstPct.normal);
        CHECK(Tune::kBurstWakes.normal);
        // The dream body (VR): CDI 12820 at 0.667.
        CHECK(Tune::kDreamBodyDisplay == 12820 && Near(Tune::kDreamBodyScale, 0.667f));
    }

    // FF 14 / handoff 10 #10: the shell takes the hit before the pool; the breaking hit's rest goes through.
    void TestShellOrder()
    {
        ShellHit a = ShellTake(13000, 5000);
        CHECK(a.absorbed == 5000 && a.through == 0 && a.left == 8000 && !a.broke);
        ShellHit b = ShellTake(a.left, 9000);
        CHECK(b.absorbed == 8000 && b.through == 1000 && b.left == 0 && b.broke);
        ShellHit c = ShellTake(0, 4000);
        CHECK(c.absorbed == 0 && c.through == 4000 && c.left == 0 && !c.broke);
        ShellHit d = ShellTake(3000, 3000);
        CHECK(d.absorbed == 3000 && d.through == 0 && d.left == 0 && d.broke);
        ShellHit e = ShellTake(50000, 0);
        CHECK(e.absorbed == 0 && e.through == 0 && e.left == 50000 && !e.broke);
        // A run of hits: the shell's total absorbed is exactly its size, the rest all reaches the pool.
        std::uint32_t left = Tune::kShell.heroic;
        std::uint64_t absorbed = 0;
        std::uint64_t through = 0;
        for (int i = 0; i < 40; ++i)
        {
            ShellHit const h = ShellTake(left, 1700);
            left = h.left;
            absorbed += h.absorbed;
            through += h.through;
        }
        CHECK(left == 0 && absorbed == Tune::kShell.heroic && through == 40u * 1700u - Tune::kShell.heroic);
    }

    // Rule 148: Fury +10% a stack every 10 s; the heroic burst at 36, 76 and 116 s is 52%, 68% and 84%.
    void TestFuryAndBurst()
    {
        CHECK(FuryStacksAt(false, 500000) == 0);
        CHECK(FuryStacksAt(true, 9999) == 0 && FuryStacksAt(true, 10000) == 1 && FuryStacksAt(true, 100000) == 10);
        CHECK(FuryStacksAt(true, 100000000) == Tune::kFuryCeiling);
        CHECK(SlumberEndMs(0) == 36000 && SlumberEndMs(1) == 76000 && SlumberEndMs(2) == 116000);
        CHECK(Near(SlumberBurstPct(true, FuryStacksAt(true, SlumberEndMs(0))), 52.f));
        CHECK(Near(SlumberBurstPct(true, FuryStacksAt(true, SlumberEndMs(1))), 68.f));
        CHECK(Near(SlumberBurstPct(true, FuryStacksAt(true, SlumberEndMs(2))), 84.f));
        CHECK(Near(SlumberBurstPct(false, 0), 50.f) && Near(SlumberBurstPct(false, 7), 50.f));
        CHECK(Near(FuryPct(50.f, 0), 50.f) && Near(FuryPct(50.f, 6), 80.f) && Near(FuryPct(10.f, 10), 20.f));
        // "60% more by the second dream and double at the 100 s kill" (S:875).
        CHECK(Near(FuryPct(100.f, FuryStacksAt(true, LucidStartMs(1) + 5000)), 160.f));
        CHECK(Near(FuryPct(100.f, FuryStacksAt(true, 100000)), 200.f));
    }

    void TestHealCap()
    {
        CHECK(SlumberHeals(false, 0) && SlumberHeals(false, 2) && !SlumberHeals(false, 3) && !SlumberHeals(false, 9));
        CHECK(SlumberHeals(true, 0) && SlumberHeals(true, 3) && SlumberHeals(true, 50));
    }

    void TestTimeline()
    {
        CHECK(LucidStartMs(0) == 20000 && LucidStartMs(1) == 60000 && LucidStartMs(2) == 100000);
        CHECK(LucidLandMs(0) == 24000 && LucidLandMs(1) == 64000);
        // The Slumber ends inside the dream (the burst wakes the dreamers before the dream's own end).
        CHECK(Tune::kSlumberCastMs < Tune::kDreamMs);
        // A fire lasts long enough that one is live at every landing (first flame 5 s, one every 15 s, 40 s each).
        for (std::uint32_t n = 0; n < 4; ++n)
        {
            std::uint64_t const land = LucidLandMs(n);
            bool any = false;
            for (std::uint64_t cast = Tune::kFlameFirstMs; cast < land; cast += Tune::kFlameEveryMs)
            {
                FireSpot f{ 0.f, 0.f, 0.f, cast + Tune::kFlameWarnMs, cast + Tune::kFlameWarnMs + Tune::kFireLifeMs };
                any = any || FireLive(f, land);
            }
            CHECK(any);
        }
        CHECK(NextDue(20000, 20000, 40000) == 60000 && NextDue(20000, 70000, 40000) == 90000);
    }

    void TestFire()
    {
        FireSpot f{ 10.f, 20.f, -54.f, 7000, 47000 };
        CHECK(!InFire(f, 6999, 10.f, 20.f, -54.f));
        CHECK(InFire(f, 7000, 10.f, 20.f, -54.f) && InFire(f, 46999, 14.9f, 20.f, -54.f));
        CHECK(!InFire(f, 47000, 10.f, 20.f, -54.f));
        CHECK(InFire(f, 20000, 13.f, 24.f, -54.f) && !InFire(f, 20000, 13.1f, 24.1f, -54.f));
        CHECK(InFire(f, 20000, 10.f, 20.f, -48.f) && !InFire(f, 20000, 10.f, 20.f, -47.f));
        CHECK(FireLive(f, 7000) && !FireLive(f, 47000));
    }

    // Rule 146 (RB-153): the dream aura outlives the kit's clock by at least 1 s (a missed wake still ends).
    void TestAuraAgainstClock()
    {
        CHECK(Tune::kDreamAuraMs >= Tune::kDreamMs + 1000);
        CHECK(Tune::kOnFireMs == Tune::kDreamMs);
    }

    // Rule 20: bots deal about half the design throughput; three dreamers at double damage.
    void TestRule20()
    {
        // The required base DPS each dreamer: normal 181 (30% of 600), heroic 695 (56% of 1,250).
        CHECK(ShellNeedsBaseDps(Tune::kShell.normal, 3) == 181);
        CHECK(ShellNeedsBaseDps(Tune::kShell.heroic, 3) == 695);
        CHECK(ShellNeedsBaseDps(Tune::kShell.heroic, 3) * 100 / Tune::kDesignDpsHeroic == 55);
        // The design group (S:863): three dreamers at 600 break 13,000 in 3.6 s; at 1,250, 50,000 in 6.7 s.
        CHECK(ShellBreakMs(Tune::kShell.normal, 3, Tune::kDesignDpsNormal) == 3612);
        CHECK(ShellBreakMs(Tune::kShell.heroic, 3, Tune::kDesignDpsHeroic) == 6667);
        // Bots at half: normal in 7.2 s (inside 12 s); heroic 13.3 s (over 12 s: designer question 7).
        CHECK(ShellBreakMs(Tune::kShell.normal, 3, Tune::kDesignDpsNormal / 2) == 7223);
        CHECK(ShellBreakMs(Tune::kShell.normal, 3, Tune::kDesignDpsNormal / 2) < Tune::kSlumberCastMs);
        CHECK(ShellBreakMs(Tune::kShell.heroic, 3, Tune::kDesignDpsHeroic / 2) == 13334);
        CHECK(ShellBreakMs(Tune::kShell.heroic, 3, Tune::kDesignDpsHeroic / 2) > Tune::kSlumberCastMs);
        CHECK(ShellBreakMs(Tune::kShell.heroic, 0, 1000) == 0xFFFFFFFFu);
    }

    void TestSource()
    {
        std::string const text = ReadFile(SourceDir() / "boss_morphaz_hazzas_rework.cpp");
        CHECK(!text.empty());
        std::size_t const morphazAt = text.find("struct boss_morphaz_rework : public");
        std::size_t const hazzasAt = text.find("struct boss_hazzas_rework : public");
        CHECK(morphazAt != std::string::npos && hazzasAt != std::string::npos && morphazAt < hazzasAt);
        {
            std::size_t const update = text.find("void UpdateAI(", morphazAt);
            std::size_t const noAssist = text.find("SunkenTempleRework::NoAssist(me);", update);
            std::size_t const victim = text.find("UpdateVictim()", update);
            CHECK(update != std::string::npos && noAssist != std::string::npos && victim != std::string::npos);
            CHECK(noAssist < victim && victim < hazzasAt);
            CHECK(Has(text, "RegisterDungeonReworkCreatureAI(boss_morphaz_rework, "
                "SunkenTempleRework::kInstanceScriptName)"));
            CHECK(Has(text, "BossAI(creature, SLOT_MORPHAZ)"));
        }
        {
            std::size_t const update = text.find("void UpdateAI(", hazzasAt);
            std::size_t const noAssist = text.find("SunkenTempleRework::NoAssist(me);", update);
            std::size_t const victim = text.find("UpdateVictim()", update);
            CHECK(update != std::string::npos && noAssist != std::string::npos && victim != std::string::npos);
            CHECK(noAssist < victim);
            CHECK(Has(text, "RegisterDungeonReworkCreatureAI(boss_hazzas_rework, "
                "SunkenTempleRework::kInstanceScriptName)"));
            CHECK(Has(text, "BossAI(creature, SLOT_HAZZAS)"));
        }
        CHECK(Has(text, "SunkenTempleTest::RegisterBoss(kKey, TestCommands())"));
        CHECK(Has(text, "OnBossPull(me, kKey"));
        CHECK(Has(text, "void AddSC_boss_morphaz_hazzas_rework()"));
        CHECK(Has(text, "DungeonKit::AddSC_dungeon_kit_dream();"));

        // The shell before the pool, in Hazzas's hook for Morphaz's hits.
        std::string const hit = Body(text, "void MorphazHit(");
        std::size_t const take = hit.find("ShellTake(_shellLeft, damage)");
        std::size_t const pool = hit.find("_pool.DamageTaken(morphaz, attacker, damage, type)");
        CHECK(take != std::string::npos && pool != std::string::npos && take < pool);
        CHECK(Has(Body(text, "void DamageTaken(", morphazAt), "MorphazDamage(me, attacker, damage, type)"));

        // The pool: Morphaz first (his corpse first), engaged at the pull; each member ticks it.
        std::string const engage = Body(text, "void JustEngagedWith(", hazzasAt);
        std::size_t const addMorphaz = engage.find("_pool.Add(morphaz)");
        std::size_t const addMe = engage.find("_pool.Add(me)");
        std::size_t const poolEngage = engage.find("_pool.Engage(me)");
        CHECK(addMorphaz != std::string::npos && addMorphaz < addMe && addMe < poolEngage);
        CHECK(Has(engage, "Describe();") && Has(engage, "ArmDream();") && Has(engage, "Mechanic::ZoneSet(me"));
        CHECK(Has(text, "MorphazTick(me);") && Has(text, "_pool.Update(me);"));

        // The hold (rule 77) and the end paths (RB-1): the stand-ins go before the dream's release.
        CHECK(Has(Body(text, "void EnterEvadeMode(", hazzasAt), "_dream.HoldsEvade(me, why)"));
        std::string const cleanup = Body(text, "void Cleanup(DreamWake why)");
        std::size_t const clearStandIns = cleanup.find("_standIns.Clear(me);");
        std::size_t const release = cleanup.find("_dream.ReleaseAll(me, why);");
        CHECK(clearStandIns != std::string::npos && release != std::string::npos && clearStandIns < release);
        CHECK(Has(cleanup, "ai->EndPair();") && Has(cleanup, "Mechanic::Cancel(me, _fireSet)"));
        CHECK(Has(cleanup, "if (why != DreamWake::OwnerDied)"));
        CHECK(Has(Body(text, "void Reset()", hazzasAt), "Cleanup(DreamWake::Reset);"));
        CHECK(Has(Body(text, "void JustDied(", hazzasAt), "Cleanup(DreamWake::OwnerDied);"));
        CHECK(Has(Body(text, "void EnterEvadeMode(", hazzasAt), "Cleanup(DreamWake::Evade);"));
        CHECK(Has(Body(text, "void EnterEvadeMode(", morphazAt), "if (PairLive(me))"));

        // Rule 150: Morphaz's corpse in the waking world, as himself; his reset puts him back in the dream.
        std::string const died = Body(text, "void JustDied(", morphazAt);
        std::size_t const phase = died.find("me->SetPhaseMask(PHASEMASK_NORMAL, true);");
        std::size_t const baseDied = died.find("BossAI::JustDied(killer);");
        CHECK(phase != std::string::npos && baseDied != std::string::npos && phase < baseDied);
        CHECK(Has(died, "me->DeMorph();"));
        CHECK(Has(Body(text, "void EnterTheDream()"), "me->SetPhaseMask(DungeonKit::kDreamPhase"));
        CHECK(Has(Body(text, "void Reset()", morphazAt), "EnterTheDream();"));
        CHECK(Has(Body(text, "void Reset()", morphazAt), "me->SetReactState(REACT_PASSIVE);"));

        // Every line map-wide; the stand-ins never woken by bots.
        CHECK(Has(text, "TEXT_RANGE_MAP"));
        CHECK(!Has(text, "Talk("));
        CHECK(Has(text, "standIn.humansOnly = true;") && Has(text, "standIn.entry = NPC_SLEEPING_DREAMER;"));

        // Sides (rule 78): the awake shapes, the dream's rocks, the both-world hits.
        CHECK(Has(Body(text, "void StartBreath()"), "DungeonKit::ApplySide(cone, DreamSide::Awake"));
        CHECK(Has(Body(text, "void StartBreath()"), "BossMechanics::TankExempt::Yes"));
        CHECK(Has(Body(text, "void CastFlame()"), "DungeonKit::ApplySide(burst, DreamSide::Awake"));
        CHECK(Has(Body(text, "void CastFlame()"), "Mechanic::ZoneSetAdd(me, _fireSet"));
        CHECK(Has(Body(text, "void DropRock()"), "DungeonKit::ApplySide(rock, DreamSide::Dream"));
        CHECK(Has(Body(text, "void SleeperBreath()"), "DungeonKit::HitBothWorlds(me, dreamers, spec)"));
        CHECK(Has(Body(text, "void Burst()"), "DungeonKit::HitBothWorlds(me, targets, spec)"));
        std::string const lucid = Body(text, "void StartLucid()");
        CHECK(Has(lucid, "BossMechanics::Role::Tank | BossMechanics::Role::Healer"));
        CHECK(Has(lucid, ".ClaimWindow(") && Has(lucid, "soak.LiftForClaimer(_fireSet)"));
        CHECK(Has(lucid, "BossMechanics::MissedSoakMode::Never"));
        std::string const land = Body(text, "void LandLucid()");
        std::size_t const enter = land.find("_dream.Enter(me, p, Ms(Tune::kDreamMs))");
        std::size_t const add = land.find("_standIns.Add(me, p);");
        CHECK(enter != std::string::npos && add != std::string::npos && enter < add);
        CHECK(Has(land, "InAnyFire(p)") && Has(land, "StartSlumber();"));
        // GA-M3: each dreamer engages Morphaz after entering (a bot's attackers then hold him).
        std::size_t const engageDream = land.find("morphaz->EngageWithTarget(p);");
        CHECK(engageDream != std::string::npos && enter < engageDream);
        // GA-m5: Morphaz takes Hazzas's loot recipient before any pool tick (his own and Hazzas's).
        CHECK(Has(Body(text, "void ShareLootRecipient()"), "morphaz->SetLootRecipient(recipient)"));
        std::string const morphazUpdate = Body(text, "void MorphazUpdate(");
        CHECK(morphazUpdate.find("ShareLootRecipient();") < morphazUpdate.find("_pool.Update(morphaz);"));
        std::string const hazzasUpdate = Body(text, "void UpdateAI(", hazzasAt);
        CHECK(hazzasUpdate.find("ShareLootRecipient();") < hazzasUpdate.find("_pool.Update(me);"));
        // GA-n5: On Fire!! leaves with the pull; GA-m6 / ruling #4 A: the fires stay NoCross, with the reason.
        CHECK(Has(cleanup, "RemoveAurasDueToSpell(SPELL_ON_FIRE, me->GetGUID())"));
        CHECK(Has(text, ".Tag(TAG_ANIMATE_FLAME).NoCross();") && Has(text, "ruling #4 A"));

        // Rule 148: every drake hit through FuryPct (Grown), the fires excepted (designer question 2).
        CHECK(Has(Body(text, "void StartBreath()"), "Grown(Tune::kBreathPct(_heroic))"));
        CHECK(Has(Body(text, "void CastFlame()"), "Grown(Tune::kFlamePct(_heroic))"));
        CHECK(Has(Body(text, "void DropRock()"), "Grown(Tune::kRocksPct(_heroic))"));
        CHECK(Has(Body(text, "void SleeperBreath()"), "Grown(Tune::kSleeperPct)"));
        CHECK(Has(Body(text, "void Burst()"), "SlumberBurstPct(_heroic, _fury)"));
        CHECK(Has(Body(text, "void Burst()"), "SlumberHeals(_heroic, _heals)"));

        // The bots' kill target: Morphaz for the DPS.
        CHECK(Has(text, "d.targets.emplace_back(uint32(NPC_MORPHAZ), int8(0), BossMechanics::Who::Dps);"));
        // Rule 156: one summary line.
        CHECK(Has(text, "LogSummary(me, kKey,"));
    }
}

int main()
{
    TestSliceAndTags();
    TestEntryAndKey();
    TestHealth();
    TestNumbers();
    TestShellOrder();
    TestFuryAndBurst();
    TestHealCap();
    TestTimeline();
    TestFire();
    TestAuraAgainstClock();
    TestRule20();
    TestSource();
    return Report("sunk_morphaz_hazzas_test");
}
