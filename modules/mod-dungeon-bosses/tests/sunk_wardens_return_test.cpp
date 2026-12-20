// Host tests for WardensReturnLogic.h and atalalarion_hard_mode.cpp (D7H, The Wardens Return; the stub WP-S0 pre-wired,
// handoff section 3.2): the spell slice, the tag block and the creature slice, the entry and the key, the health, and
// the stub's source rules (the package registration, the fight hooks, the boss's hard mode pull), and D7H's own: the
// ids, tags and lines, the landing order, the hold, the kits, the taken cycle, the numbers and the source rules.
#include "../src/SunkenTemple/WardensReturnLogic.h"
#include "check.h"
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

using namespace WardensReturn;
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

    void TestSliceAndTags()
    {
        CHECK(kSpellSlice.first == 224370 && kSpellSlice.last == 224449);
        CHECK(R::kSpellsReservation.Contains(kSpellSlice.first) && R::kSpellsReservation.Contains(kSpellSlice.last));
        CHECK(kSpellsUsed <= kSpellSlice.Size());
        CHECK(kTagBlock.first == 1560 && kTagBlock.last == 1569);
        CHECK(R::kDrillTagBlock.Contains(kTagBlock.first) && R::kDrillTagBlock.Contains(kTagBlock.last));
        CHECK(kCreatureSlice.first == 302195 && kCreatureSlice.last == 302209);
        CHECK(R::kCreaturesReservation.Contains(kCreatureSlice.first)
            && R::kCreaturesReservation.Contains(kCreatureSlice.last));
        CHECK(Tune::kWarnFloorMs >= 1500);
    }

    void TestEntryAndKey()
    {
        CHECK(kSlot == R::SLOT_ATALALARION && kKillSlot == R::SLOT_HM_ATALALARION);
        CHECK(kEntry == 8580);
        CHECK(std::string(kKey) == R::kKeyAtalHardMode);
    }

    void TestHealth()
    {
        CHECK(Tune::kHealth == R::Health::kAtalHardMode);
        CHECK(Tune::kHealth >= R::Health::kAtalalarion.heroic);
        CHECK(Tune::kPitDefenderHealth >= R::Health::kStatueDefender.normal);
    }

    void TestSource()
    {
        {
            std::string const text = ReadFile(SourceDir() / "atalalarion_hard_mode.cpp");
            CHECK(!text.empty());
            CHECK(Has(text, "void AddSC_atalalarion_hard_mode_rework()"));
            CHECK(Has(text, "SunkenTempleTest::RegisterBoss(WardensReturn::kKey, TestCommands())"));
            CHECK(Has(text, "AtalalarionRework::WardensReturnRegistered()"));
            // D7H: the factory, the pit Defenders' AI under its bound name, the `.dbtest` land row.
            CHECK(Has(text, "AtalalarionRework::RegisterWardensReturn("));
            CHECK(Has(text, "std::make_unique<WardensReturnPackageImpl>(fight)"));
            CHECK(Has(text, std::string("RegisterDungeonReworkCreatureAI(") + kPitScriptName + ","));
            CHECK(Has(text, std::string("struct ") + kPitScriptName + " : public ScriptedAI"));
            CHECK(Has(text, "{ \"land\",  HandleLand,  SEC_GAMEMASTER, Console::No }"));
            // No chain by itself; the death is the chain; heroic only; the health and its wipe path.
            CHECK(Has(text, "fight.SetAutoChains(false);"));
            CHECK(!Has(text, "SetAutoChains(true)"));
            CHECK(Has(text, "fight.DropChain(statue, \"defender\")"));
            CHECK(Has(text, "if (!boss || !fight.Heroic())"));
            CHECK(Has(text, "DungeonKit::Flex::SetHealth(boss, Tune::kHealth, true);"));
            CHECK(Has(text, "DungeonKit::Flex::SetHealth(boss, _baseHealth, true);"));
            CHECK(Has(text, "DungeonKit::Flex::SetHealth(me, Tune::kPitDefenderHealth, true);"));
            // KT-ST's driver, never forked: the pit's kit is PitKit (KitFor(true)), the boss's TakenKit.
            CHECK(Has(text, "_powers.Arm(me, PitKit(), SunkenTempleKit::PowerBit(_power)"));
            CHECK(Has(text, "_taken.Arm(boss, TakenKit(), 0, \"atalalarion\");"));
            CHECK(Has(text, "_taken.SetPctScale("));
            CHECK(Has(text, "_taken.Take(boss, *power, first)"));
            CHECK(Has(text, "_taken.ClearBleed(fight.Boss())"));
            // F-1: the pit's kept kit on the kit's shared DefenderExtras (no local copy), the shapes bounded (rule 12),
            // the taken powers mirrored into the landed pit Defender's descriptor (one owner).
            CHECK(Has(text, "SunkenTempleKit::DefenderExtras _extras;"));
            CHECK(Has(text, "_extras.Arm(me, _extraBits, true, _bounds, std::move(hooks));"));
            CHECK(Has(text, "_extras.CheckBars(me);") && Has(text, "_extras.Act(me);"));
            CHECK(Has(text, "_extras.Stop(me);") && Has(text, "_extras.OnAddDied(summon);"));
            CHECK(Has(text, "SunkenTempleKit::DefenderExtras::Describe(d, entry,"));
            CHECK(Has(text, "_taken.MirrorDescriptorTo(fight.Boss(), pit);"));
            // RF-1A MJ-1: the dead pit Defender stops being the mirror before the boss takes his power.
            {
                std::size_t const died = text.find("void OnSummonDied(AtalalarionFight& fight, Creature* summon");
                CHECK(died != std::string::npos);
                std::size_t const clear = text.find("_taken.MirrorDescriptorTo(boss, nullptr);", died);
                std::size_t const take = text.find("_taken.Take(boss, *power, first)", died);
                CHECK(clear != std::string::npos && take != std::string::npos && clear < take);
                CHECK(text.find("if (boss && _taken.Mirror() == summon->GetGUID())", died) < clear);
            }
            // RF-1A NT-1: the hm-rend line keys on the last logged count (once at the cap).
            CHECK(Has(text, "if (!RendLogged(stacks, _c.rendLogged, cap))"));
            CHECK(Has(text, "_c.rendLogged = stacks;"));
            CHECK(Has(text, "_powers.SetBounds(_bounds);") && Has(text, "_taken.SetBounds(FloorBounds(kSlot));"));
            for (char const* gone : { "void Cleave(", "void Totem(", "void UpdateTotems(", "bool ShieldSlam(",
                     "void SummonGuardians(", "void StartBolt(", "void StartWave(", "void Renew(", "kBoltBar",
                     "kWaveBar", "DescribePitExtras(" })
                CHECK(!Has(text, gone));
            {
                std::size_t const set = text.find("_powers.SetBounds(_bounds);");
                std::size_t const arm = text.find("_powers.Arm(me, PitKit()");
                CHECK(set != std::string::npos && arm != std::string::npos && set < arm);
            }
            // R-1 GC M1: the taken Rending stacks per landed swing (OnMeleeHit), only once Gasher's power is held.
            CHECK(Has(text, "void OnMeleeHit(AtalalarionFight& fight, Unit* victim) override"));
            CHECK(Has(text, "!_taken.Holds(DefenderPower::RendingStrikes)"));
            CHECK(Has(text, "SunkenTempleKit::RendingStrike(fight.Boss(), _taken.Kit().rending, victim)"));
            CHECK(Has(text, "std::optional<uint32> const first = TakenFirstMs(*power, fight.CycleMs());"));
            CHECK(Has(text, "_taken.Stop(boss, why);"));
            // Rule 6 on the pit Defender: one Shutdown on death, evade, orphan and the fight's end.
            CHECK(Has(text, "ai->Shutdown(why);"));
            CHECK(Has(text, "Shutdown(\"death\");"));
            CHECK(Has(text, "Shutdown(\"orphan\");"));
            CHECK(Has(text, "Mechanic::EndEncounter(me);"));
            // Rule 29 (LESSONS L1): NoAssist before UpdateVictim in the pit Defender's UpdateAI.
            {
                std::size_t const update = text.find("    void UpdateAI(uint32 diff) override");
                CHECK(update != std::string::npos);
                std::size_t const noAssist = text.find("SunkenTempleRework::NoAssist(me);", update);
                std::size_t const victim = text.find("UpdateVictim()", update);
                CHECK(noAssist != std::string::npos && victim != std::string::npos && noAssist < victim);
            }
            // Bots never arm (the statue AI refuses them): the package never arms or reads a bot itself.
            CHECK(!Has(text, "IsBotPlayer"));
            // The lines (rule 99): every group the package speaks is its own (10 and up).
            CHECK(Has(text, "fight.Say(YELL_HM_LANDS, pit);"));
            CHECK(Has(text, "fight.Say(EMOTE_HM_TAKES, summon);"));
            CHECK(Has(text, "fight.Say(YELL_HM_FAST);"));
            CHECK(Has(text, "fight.Say(YELL_HM_LAST);"));
        }
        {
            std::string const text = ReadFile(SourceDir() / "AtalalarionFight.h");
            CHECK(!text.empty());
            CHECK(Has(text, "class AtalalarionFight"));
            CHECK(Has(text, "class WardensReturnPackage"));
            CHECK(Has(text, "void RegisterWardensReturn(WardensReturnFactory factory);"));
            CHECK(Has(text, "AtalalarionFight* FindAtalalarionFight(Map* map);"));
            CHECK(Has(text, "virtual void OnMeleeHit(AtalalarionFight& /*fight*/, Unit* /*victim*/) { }"));
        }
        {
            std::string const text = ReadFile(SourceDir() / "boss_atalalarion_rework.cpp");
            CHECK(!text.empty());
            CHECK(Has(text, "_package = AtalalarionRework::CreateWardensReturn(*this);"));
            CHECK(Has(text, "instance->GetData(DATA_ATAL_HM_PULL) != 0"));
            CHECK(Has(text, "SunkenTempleTest::HandleAtalHardMode"));
            // R-1 GC M1: every landed swing (DIRECT_DAMAGE, absorbed too) goes to the package before the zero check.
            std::size_t const dealt = text.find("void DamageDealt(Unit* victim, uint32& damage, DamageEffectType type");
            CHECK(dealt != std::string::npos);
            std::size_t const hook = text.find("_package->OnMeleeHit(*this, victim);", dealt);
            std::size_t const zero = text.find("if (!damage)", dealt);
            CHECK(hook != std::string::npos && zero != std::string::npos && hook < zero);
            // RF-1A MN-1: only his own swing on his victim stacks the Rending (a split aura's DIRECT_DAMAGE share to
            // its caster, from a swing, a spell or a bleed tick, never does): the latch around DoMeleeAttackIfReady.
            CHECK(Has(text, "if (_package && victim && _swinging && victim == me->GetVictim())"));
            {
                std::size_t const update = text.find("    void UpdateAI(uint32 diff) override");
                CHECK(update != std::string::npos);
                std::size_t const on = text.find("_swinging = true;", update);
                std::size_t const swing = text.find("DoMeleeAttackIfReady();", update);
                std::size_t const off = text.find("_swinging = false;", update);
                CHECK(on != std::string::npos && swing != std::string::npos && off != std::string::npos);
                CHECK(on < swing && swing < off);
            }
        }
    }

    // ---- D7H -------------------------------------------------------------------------------------------------------

    void TestIds()
    {
        CHECK(SPELL_FEATHER_GASHER == 224370 && SPELL_FEATHER_MIJAN == 224375);
        CHECK(kSpellsUsed == 6);
        for (std::size_t i = 0; i < kFeatherSpells.size(); ++i)
        {
            CHECK(kFeatherSpells[i] == kSpellSlice.first + i);
            CHECK(kSpellSlice.Contains(kFeatherSpells[i]));
            CHECK(kFeatherVisuals[i] == 94218 + i);     // _visuals.py SV_MARKERS, one feather a power
        }
        CHECK(NPC_PIT_GASHER == 302195 && NPC_PIT_MIJAN == 302200);
        CHECK(kCreaturesUsed == 6);
        for (std::size_t i = 0; i < kPitEntries.size(); ++i)
        {
            CHECK(kPitEntries[i] == kCreatureSlice.first + i);
            CHECK(kCreatureSlice.Contains(kPitEntries[i]));
        }
        CHECK(std::string(kPitScriptName) == "npc_sunk_pit_defender_rework");
    }

    // G1-TAGS-READY (FINAL): 1560 seal, 1561 held, 1562 clip, 1563 feathers; 1564 this WP's live-only landing.
    void TestTags()
    {
        CHECK(TAG_SEAL == 1560 && TAG_HELD == 1561 && TAG_CLIP == 1562 && TAG_FEATHERS == 1563);
        CHECK(TAG_LANDING == 1564);
        CHECK(kTagBlock.Contains(TAG_LANDING));
        // The pit Defenders and the taken powers carry D8's numbers (one tag a power everywhere).
        SunkenTempleKit::DefenderKit const taken = TakenKit();
        CHECK(taken.fork.tag == 1573 && taken.wall.tag == 1575 && taken.volley.tag == 1576);
        SunkenTempleKit::DefenderKit const pit = PitKit();
        CHECK(pit.fork.tag == 1573 && pit.wall.tag == 1575 && pit.volley.tag == 1576);
    }

    void TestTexts()
    {
        CHECK(YELL_HM_LANDS == 10 && EMOTE_HM_TAKES == 11 && YELL_HM_FAST == 12 && YELL_HM_LAST == 13);
    }

    // The Altar's order: Gasher, Zul'Lor, Zolo, Loro, Hukku, Mijan on statues 1 to 6.
    void TestOrder()
    {
        for (std::size_t i = 0; i < kDefenderPowerCount; ++i)
        {
            DefenderPower const p = static_cast<DefenderPower>(i);
            CHECK(PitEntry(p) == kPitEntries[i]);
            CHECK(PowerOfPit(kPitEntries[i]) == p);
            CHECK(IsPitDefender(kPitEntries[i]));
            CHECK(StatueAt(i) == i + 1);
            CHECK(StatueOfPit(kPitEntries[i]) == i + 1);
            CHECK(StatueEntryOfPit(kPitEntries[i]) == R::kDefenderEntries[i]);
            CHECK(FeatherOf(p) == kFeatherSpells[i]);
        }
        CHECK(StatueEntryOfPit(NPC_PIT_GASHER) == 5713 && StatueEntryOfPit(NPC_PIT_MIJAN) == 5717);
        CHECK(StatueAt(6) == 0);
        CHECK(!IsPitDefender(5713) && !IsPitDefender(kEntry) && StatueOfPit(5713) == 0);
        CHECK(PitEntry(static_cast<DefenderPower>(6)) == 0);
        // The kept stock kit is D8's by the statue entry: Gasher none, everyone else his.
        CHECK(Defenders::ExtrasOf(StatueEntryOfPit(NPC_PIT_GASHER)) == Defenders::EXTRA_NONE);
        CHECK(Defenders::ExtrasOf(StatueEntryOfPit(NPC_PIT_ZULLOR)) == Defenders::EXTRA_CLEAVE);
        CHECK(Defenders::ExtrasOf(StatueEntryOfPit(NPC_PIT_ZOLO)) == Defenders::EXTRA_TOTEM);
        CHECK(Defenders::ExtrasOf(StatueEntryOfPit(NPC_PIT_LORO)) == Defenders::EXTRA_SLAM);
        CHECK(Defenders::ExtrasOf(StatueEntryOfPit(NPC_PIT_HUKKU))
            == (Defenders::EXTRA_GUARDIANS | Defenders::EXTRA_BOLT));
        CHECK(Defenders::ExtrasOf(StatueEntryOfPit(NPC_PIT_MIJAN)) == (Defenders::EXTRA_WAVE | Defenders::EXTRA_RENEW));
    }

    // S:1663: 5 s into the fight, 8 s after each chain; the jump ends on the landing.
    void TestLandings()
    {
        CHECK(Tune::kFirstLandMs == 5000 && Tune::kNextLandMs == 8000);
        CHECK(JumpStartAt(Tune::kFirstLandMs) + Tune::kJumpMs == Tune::kFirstLandMs);
        CHECK(JumpStartAt(1000) == 0);
        CHECK(std::fabs(JumpSpeedXY(30.f) - 20.f) < 1e-3f);
        CHECK(JumpSpeedXY(0.f) == 1.f);
        // Every ledge-to-seal jump is 25 to 40 yd (the speed stays a jump, not a teleport).
        for (std::size_t i = 0; i < R::kStatueCount; ++i)
        {
            float const dx = R::kDefenderSpots[i].x - R::kSeals[i].x;
            float const dy = R::kDefenderSpots[i].y - R::kSeals[i].y;
            float const d = std::sqrt(dx * dx + dy * dy);
            CHECK(d > 20.f && d < 40.f);
            CHECK(JumpSpeedXY(d) > 10.f && JumpSpeedXY(d) < 30.f);
        }
        CHECK(Tune::kJumpMs + Tune::kLandGraceMs < Tune::kNextLandMs);
    }

    // P4: held at 20% until he stands in the seal and 26 s have passed since the last bind.
    void TestHold()
    {
        CHECK(Tune::kHoldPct == 20.f && Tune::kHoldReleaseSinceBindMs == 26000);
        CHECK(!HoldReleased(false, 0));
        CHECK(!HoldReleased(false, 60000));
        CHECK(!HoldReleased(true, 25999));
        CHECK(HoldReleased(true, 26000));
        CHECK(HoldBeatInMs(0) == 26000);
        CHECK(HoldBeatInMs(20000) == 6000);
        CHECK(HoldBeatInMs(26000) == 0 && HoldBeatInMs(90000) == 0);
        CHECK(Tune::kTargetPitDefender > Defenders::Tune::kTargetTotem);
        CHECK(Tune::kTargetPitDefender > PitKit().ward.targetPriority);
        CHECK(FastKill(14999) && !FastKill(15000));
    }

    // The pit Defender is D8's at the heroic column; the boss takes KT-ST's preset with D8's ids.
    void TestKits()
    {
        SunkenTempleKit::DefenderKit const pit = PitKit();
        SunkenTempleKit::DefenderKit const d8 = Defenders::KitFor(true);
        CHECK(pit.fork.pct == d8.fork.pct && pit.volley.pct == d8.volley.pct);
        CHECK(pit.fork.pct == 30.f && pit.volley.pct == 40.f && pit.frailty.damageTakenPct == 25.f);
        CHECK(pit.rending.maxStacks == 0 && pit.ward.lifeMs == 0 && pit.ward.wardHealth == 5000);
        CHECK(pit.frailty.debuffSpell == Defenders::SPELL_FRAILTY_H);

        SunkenTempleKit::DefenderKit const taken = TakenKit();
        SunkenTempleKit::DefenderKit const preset = SunkenTempleKit::TakenDefenderKit();
        CHECK(taken.rending.strikeSpell == 0);
        CHECK(taken.rending.bleedSpell == Defenders::SPELL_REND);
        CHECK(taken.frailty.castSpell == Defenders::SPELL_FRAILTY_BAR);
        CHECK(taken.frailty.debuffSpell == Defenders::SPELL_FRAILTY_H);
        CHECK(taken.fork.spell == Defenders::SPELL_FORK_LOOK && taken.fork.resolveSpell == Defenders::SPELL_FORK);
        CHECK(taken.wall.lookAura == Defenders::SPELL_SHIELD_WALL);
        CHECK(taken.volley.castSpell == Defenders::SPELL_VOLLEY_BAR);
        CHECK(taken.volley.resolveSpell == Defenders::SPELL_VOLLEY);
        CHECK(taken.ward.wardEntry == Defenders::NPC_HEALING_WARD);
        CHECK(taken.ward.healSpell == Defenders::SPELL_WARD_HEAL);
        // The preset's cadences and values stay (the spec's cycle: Frailty and the Volley every 20 s, Lightning every
        // 10 s, the ward every 20 s at 1%).
        CHECK(taken.frailty.cadence.everyMs == preset.frailty.cadence.everyMs);
        CHECK(taken.frailty.cadence.everyMs == 20000);
        CHECK(taken.volley.cadence.everyMs == 20000 && taken.fork.cadence.everyMs == 10000);
        CHECK(taken.ward.cadence.everyMs == 20000 && taken.ward.healPct == 1.f);
        CHECK(taken.frailty.castMs == 2000 && taken.volley.castMs == 3000);
        CHECK(taken.fork.pct == preset.fork.pct && taken.volley.pct == preset.volley.pct);
    }

    // His 20 s cycle with everything taken (S:1683): Frailty at 0, Lightning at 4 and 14, the ward at 10, the bleed at
    // 16, the Volley at 17.
    void TestTakenCycle()
    {
        CHECK(TakenFirstMs(DefenderPower::Frailty, 0) == 0u);
        CHECK(TakenFirstMs(DefenderPower::ForkedLightning, 0) == 4000u);
        CHECK(TakenFirstMs(DefenderPower::HealingWard, 0) == 10000u);
        CHECK(TakenFirstMs(DefenderPower::Volley, 0) == 17000u);
        CHECK(TakenFirstMs(DefenderPower::Volley, 18000) == 19000u);
        CHECK(TakenFirstMs(DefenderPower::Frailty, 25000) == 15000u);
        CHECK(!TakenFirstMs(static_cast<DefenderPower>(6), 0));
        // Off the clock: Shield Wall (passive) and the Rending (per landed swing, R-1 GC M1).
        CHECK(!TakenOnClock(DefenderPower::ShieldWall) && !TakenOnClock(DefenderPower::RendingStrikes));
        CHECK(TakenOnClock(DefenderPower::Frailty) && TakenOnClock(DefenderPower::Volley));
        CHECK(!TakenFirstMs(DefenderPower::RendingStrikes, 0) && !TakenFirstMs(DefenderPower::RendingStrikes, 5000));
        CHECK(!TakenFirstMs(DefenderPower::ShieldWall, 0));
    }

    // The taken Rending (S:1677, S:1691; ruling #6 A): a stack per landed swing, never by the clock, uncapped on heroic
    // (the aura byte's 255 at most), cleared by a bind; at his 3.0 s swing a 35 s gap reaches the spec's 11 stacks.
    void TestTakenRending()
    {
        SunkenTempleKit::DefenderKit const taken = TakenKit();
        CHECK(taken.rending.strikeSpell == 0);                              // his own melee is the Strike
        CHECK(taken.rending.cadence.firstMs == Tune::kNoClockMs && taken.rending.cadence.everyMs == 0);
        CHECK(taken.rending.maxStacks == 0);                                // uncapped (heroic)
        // The driver's clock with that cadence never comes due inside any fight (a day later: still not).
        SunkenTempleKit::PowerClock clock;
        clock.Arm(1000, taken.rending.cadence);
        CHECK(!clock.Due(1000 + 24ull * 3600ull * 1000ull));
        // Swings in a 35 s gap between binds, then the bind clears.
        std::uint32_t stacks = 0;
        std::uint32_t const swings = 35000 / Tune::kSwingMs;
        for (std::uint32_t i = 0; i < swings; ++i)
            stacks = SunkenTempleKit::RendingStacksAfter(stacks, taken.rending.maxStacks);
        CHECK(stacks == 11);
        for (std::uint32_t i = 0; i < 300; ++i)
            stacks = SunkenTempleKit::RendingStacksAfter(stacks, taken.rending.maxStacks);
        CHECK(stacks == 255);                                               // the aura's byte: the only ceiling
        std::uint32_t const cap = SunkenTempleKit::RendingStacksAfter(255u, taken.rending.maxStacks);
        CHECK(cap == 255);
        CHECK(RendLogged(1, 0, cap) && RendLogged(5, 1, cap) && RendLogged(10, 5, cap) && !RendLogged(2, 1, cap)
            && !RendLogged(11, 10, cap) && !RendLogged(0, 0, cap));
        // RF-1A NT-1: a bleed pinned at the cap logs once, not on every swing (255 % 5 == 0).
        CHECK(RendLogged(255, 250, cap) && !RendLogged(255, 255, cap));
        {
            std::uint32_t lines = 0;
            std::uint32_t last = 0;
            std::uint32_t at = 0;
            for (std::uint32_t i = 0; i < 400; ++i)
            {
                at = SunkenTempleKit::RendingStacksAfter(at, taken.rending.maxStacks);
                if (RendLogged(at, last, cap))
                {
                    ++lines;
                    last = at;
                }
            }
            CHECK(at == 255 && lines == 1 + 51);                            // 1, 5, 10 .. 255: the cap once
        }
    }

    // Every value at least heroic (S:1694): the boss above heroic, a pit Defender is 40,000; the HealthModifier the
    // DT file binds lands on 40,000 at level 49.
    void TestNumbers()
    {
        CHECK(Tune::kHealth == 610000 && Tune::kPitDefenderHealth == 40000);
        CHECK(std::fabs(Tune::kPitModifierWarrior * float(R::kBaseHealthWarrior49) - 40000.f) < 5.f);
        CHECK(std::fabs(Tune::kPitModifierPaladin * float(R::kBaseHealthPaladin49) - 40000.f) < 5.f);
        CHECK(std::fabs(Tune::kPitModifierMage * float(R::kBaseHealthMage49) - 40000.f) < 5.f);
        CHECK(BaseBeforeHardMode(550000, 5) == 550000);
        CHECK(BaseBeforeHardMode(0, 5) == 0);
        // The budget (S:1690): 4,720 a second for 182 s plus the binds' 31,000 covers him, the six pit Defenders and
        // their adds (Guardians 15,000; totems, skeletons and wards about 25,000) within 1%.
        double const budget = 4720.0 * 182.0 + 31000.0;
        double const health = double(Tune::kHealth) + 6.0 * double(Tune::kPitDefenderHealth) + 15000.0 + 25000.0;
        CHECK(std::fabs(health - budget) / budget < 0.01);
    }

    void TestSummary()
    {
        Counters c;
        c.landed = 6;
        c.bound = 5;
        c.missed = 1;
        std::string const line = SummaryLine(c);
        CHECK(Has(line, "landed=6") && Has(line, "bound=5") && Has(line, "missed=1") && Has(line, "taken=0"));
        c.rendSwings = 14;
        c.rendMax = 11;
        CHECK(Has(SummaryLine(c), "rend_swings=14") && Has(SummaryLine(c), "rend_max=11"));
    }
}

int main()
{
    TestSliceAndTags();
    TestEntryAndKey();
    TestHealth();
    TestSource();
    TestIds();
    TestTags();
    TestTexts();
    TestOrder();
    TestLandings();
    TestHold();
    TestKits();
    TestTakenCycle();
    TestTakenRending();
    TestNumbers();
    TestSummary();
    return Report("sunk_wardens_return_test");
}
