// Host tests for JammalanOgomLogic.h and boss_jammalan_ogom_rework.cpp (D4, Jammal'an and Ogom): the spell slice, the
// tag block (G1's numbers) and the creature slice, the entry and the key, the health, the kits by boss, stage and
// difficulty, the lead, the kill pick, Devoured's arithmetic, the lair arena cut round the kept packs, and the source
// rules (NoAssist before UpdateVictim, the bar latch on every bar, the second-death DONE and the lootless first corpse,
// the one encounter owner, the summary line, Devoured through BuffedPct).
#include "../src/SunkenTemple/JammalanOgomLogic.h"
#include "check.h"
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

using namespace JammalanOgom;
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
        return std::fabs(a - b) < 0.001f;
    }

    void TestSliceAndTags()
    {
        CHECK(kSpellSlice.first == 223860 && kSpellSlice.last == 223959);
        CHECK(R::kSpellsReservation.Contains(kSpellSlice.first) && R::kSpellsReservation.Contains(kSpellSlice.last));
        CHECK(kSpellsUsed <= kSpellSlice.Size());
        CHECK(kSpellsUsed == 29 && SPELL_SMITE_BAR == 223860 && SPELL_PENANCE_BOLT == 223888);
        CHECK(kTagBlock.first == 1470 && kTagBlock.last == 1489);
        CHECK(R::kDrillTagBlock.Contains(kTagBlock.first) && R::kDrillTagBlock.Contains(kTagBlock.last));
        // G1-TAGS-READY row 4: the same number for the same mechanic.
        CHECK(TAG_HOLY_NOVA == 1470 && TAG_SMITE == 1471 && TAG_SCREAM == 1472 && TAG_CONSECRATION == 1473);
        CHECK(TAG_STORM == 1474 && TAG_KILL_ORDER == 1475 && TAG_DISPELS == 1476 && TAG_SCRIPTED == 1477);
        CHECK(TAG_DEVOURED == 1478);
        CHECK(kCreatureSlice.first == 302145 && kCreatureSlice.last == 302149);
        CHECK(R::kCreaturesReservation.Contains(kCreatureSlice.first)
            && R::kCreaturesReservation.Contains(kCreatureSlice.last));
        CHECK(Tune::kWarnFloorMs >= 1500);
    }

    void TestEntryAndKey()
    {
        CHECK(kSlot == R::SLOT_JAMMALAN && kSlot == 3);
        CHECK(kEntryJammalan == 5710 && kEntryOgom == 5711);
        CHECK(kCreditSpell == 224500);
        CHECK(std::string(kKey) == R::kKeyJammalan);
        CHECK(kSpawnJammalan == 39737 && kSpawnOgom == 39827);
    }

    void TestHealth()
    {
        CHECK(Tune::kEachHealth.normal == R::Health::kJammalanOgomEach.normal);
        CHECK(Tune::kEachHealth.normal == 150000 && Tune::kEachHealth.heroic == 175000);
        CHECK(Tune::kSurvivorHealth.normal == 230000 && Tune::kSurvivorHealth.heroic == 275000);
        CHECK(Tune::kSurvivorHealth.normal > Tune::kEachHealth.normal);
        CHECK(Tune::kEachHealth.heroic > Tune::kEachHealth.normal);
    }

    // The spec's numbers (S:1089).
    void TestTune()
    {
        CHECK(Tune::kSmiteCastMs == 2000 && Tune::kSmiteEveryMs == 12000);
        CHECK(Near(Tune::kSmitePct(false), 25.f) && Near(Tune::kSmitePct(true), 60.f));
        CHECK(Near(Tune::kNovaRadiusYd, 6.f) && Tune::kNovaWarnMs == 2000 && Tune::kNovaLingerMs == 12000);
        CHECK(Tune::kNovaTickMs == 2000 && Near(Tune::kNovaBurstPct, 10.f));
        CHECK(Near(Tune::kNovaPct(false), 40.f) && Near(Tune::kNovaPct(true), 50.f));
        CHECK(Tune::kHolyFireEveryMs == 15000 && Tune::kHolyFireMs == 12000);
        CHECK(Tune::kHolyFireHundredths(false) == 400 && Tune::kHolyFireHundredths(true) == 600);
        CHECK(Tune::kBoltCastMs == 2000 && Tune::kBoltEveryMs == 4000 && Near(Tune::kBoltPct, 10.f));
        CHECK(Tune::kWeaknessEveryMs == 15000 && Tune::kWeaknessMs == 16000 && Tune::kWeaknessHundredths == 400);
        CHECK(Tune::kWeaknessDamageDonePct == -25);
        CHECK(Tune::kDevourCastMs == 4000);
        CHECK(Tune::kJamCycleMs == 25000 && Tune::kJamNovaAtMs[0] == 3000 && Tune::kJamNovaAtMs[1] == 15000);
        CHECK(Tune::kSermonAtMs == 6000 && Tune::kScreamAtMs == 12000 && Tune::kPenanceAtMs == 20000);
        CHECK(Tune::kSermonMs(false) == 16000 && Tune::kSermonMs(true) == 20000);
        CHECK(Tune::kSermonHundredths(false) == 300 && Tune::kSermonHundredths(true) == 600);
        CHECK(Tune::kScreamCastMs == 2500 && Near(Tune::kScreamRadiusYd, 15.f) && Tune::kScreamFearMs == 2000);
        CHECK(Tune::kPenanceMs == 3000 && Tune::kPenancePulses == 3);
        CHECK(Near(Tune::kPenancePct(false), 10.f) && Near(Tune::kPenancePct(true), 15.f));
        CHECK(Tune::kOgomCycleMs == 20000 && Tune::kHolyStrikeAtMs == 2000 && Tune::kConsecrationAtMs == 5000);
        CHECK(Tune::kStormAtMs == 12000);
        CHECK(Tune::kHolyStrikeMs == 30000 && Tune::kHolyStrikeTakenPct == 50);
        CHECK(Near(Tune::kConsecrationRadiusYd, 10.f) && Tune::kConsecrationMs == 60000);
        CHECK(Near(Tune::kConsecrationPct(false), 10.f) && Near(Tune::kConsecrationPct(true), 20.f));
        CHECK(Near(Tune::kConsecrationTankPct(false), 15.f) && Near(Tune::kConsecrationTankPct(true), 30.f));
        CHECK(Tune::kStormCastMs == 2000);
        CHECK(Near(Tune::kStormPct(false), 30.f) && Near(Tune::kStormPct(true), 40.f));
        CHECK(Tune::kHammerTargets == 2 && Tune::kHammerMs == 2000);
        CHECK(Near(Tune::kDevouredHealPct, 10.f) && Near(Tune::kDevouredDamagePct, 20.f));
        // Rule 7: every warned hit at least the floor (the Consecration's "None" takes the floor, Q5).
        CHECK(Tune::kConsecrationWarnMs == Tune::kWarnFloorMs);
        // Kick and dispel order (the S0 kick, dispel and immunity table).
        CHECK(Tune::kKickSmite > Tune::kKickBolt && Tune::kKillFirst > Tune::kKillSecond);
        CHECK(Tune::kDispelHammer >= Tune::kDispelSermon && Tune::kDispelSermon > Tune::kDispelHolyFire);
        CHECK(Tune::kDispelHolyFire > Tune::kDispelWeakness);
    }

    void TestKits()
    {
        Kit const j1 = KitFor(true, false, false);
        CHECK(j1.smite && j1.nova && j1.holyFire && !j1.bolt && !j1.weakness && !j1.jamCycle && !j1.ogomCycle);
        Kit const o1 = KitFor(false, false, true);
        CHECK(!o1.smite && !o1.nova && !o1.holyFire && o1.bolt && o1.weakness && !o1.jamCycle && !o1.ogomCycle);
        Kit const j2 = KitFor(true, true, false);
        CHECK(j2.jamCycle && !j2.ogomCycle && !j2.smite && !j2.nova && !j2.holyFire && !j2.bolt && !j2.weakness);
        Kit const o2 = KitFor(false, true, false);
        CHECK(o2.ogomCycle && !o2.jamCycle && !o2.smite && !o2.nova && !o2.holyFire && !o2.bolt && !o2.weakness);
        // Heroic stage 2: both stage 1 lists too; Smite stays Jammal'an's; Ogom gains the 12 s Nova.
        Kit const j2h = KitFor(true, true, true);
        CHECK(j2h.jamCycle && j2h.smite && !j2h.nova && j2h.holyFire && j2h.bolt && j2h.weakness);
        Kit const o2h = KitFor(false, true, true);
        CHECK(o2h.ogomCycle && !o2h.smite && o2h.nova && o2h.holyFire && o2h.bolt && o2h.weakness);
    }

    void TestLead()
    {
        CHECK(LeadOf(true, true) == Lead::Jammalan);
        CHECK(LeadOf(true, false) == Lead::Jammalan);
        CHECK(LeadOf(false, true) == Lead::Ogom);
        CHECK(LeadOf(false, false) == Lead::None);
    }

    void TestPick()
    {
        // Under the minimum: the pick holds.
        CHECK(NextPick(Pick::Ogom, Tune::kPickMinDamage - 1, 0) == Pick::Ogom);
        // 60% on Jammal'an: the bots follow; 59%: they do not.
        CHECK(NextPick(Pick::Ogom, 6000, 4000) == Pick::Jammalan);
        CHECK(NextPick(Pick::Ogom, 5900, 4100) == Pick::Ogom);
        // Back to Ogom the same way; a split in between holds (no flapping).
        CHECK(NextPick(Pick::Jammalan, 5000, 5000) == Pick::Jammalan);
        CHECK(NextPick(Pick::Jammalan, 4000, 6000) == Pick::Ogom);
        CHECK(NextPick(Pick::Ogom, 0, 100000) == Pick::Ogom);
        CHECK(std::string(PickName(Pick::Ogom)) == "ogom" && std::string(PickName(Pick::Jammalan)) == "jammalan");
    }

    void TestDevoured()
    {
        CHECK(DevouredStacksAfter(0) == 1 && DevouredStacksAfter(5) == 6);
        CHECK(DevouredStacksAfter(Tune::kDevouredCeiling) == Tune::kDevouredCeiling);
        CHECK(Near(DevouredPct(30.f, 0), 30.f));
        CHECK(Near(DevouredPct(30.f, 1), 36.f));
        CHECK(Near(DevouredPct(10.f, 5), 20.f));      // 5 deaths: +100%, no cap below the ceiling
        CHECK(DevouredAmount(1000, 0) == 1000 && DevouredAmount(1000, 2) == 1400);
    }

    void TestStormBearings()
    {
        CHECK(Near(StormBearing(0, 5), 0.f));
        CHECK(Near(StormBearing(1, 4), DungeonKit::kTwoPi / 4.f));
        CHECK(Near(StormBearing(0, 0), 0.f));
    }

    // GA-m8: the Storm lands on the ring inside the lair, else on Ogom's spot (never off the floor).
    void TestStormLanding()
    {
        R::Arena const arena = R::ArenaFor(R::SLOT_JAMMALAN);
        R::Vec2 const ogom{ R::kOgomSpawn.x, R::kOgomSpawn.y };
        for (std::uint32_t i = 0; i < 5; ++i)
        {
            auto const [at, z] = StormLanding(arena, ogom, R::kOgomSpawn.z, StormBearing(i, 5));
            CHECK(arena.Contains(at, z) && Near(z, R::kOgomSpawn.z));
            CHECK(DungeonKit::Distance(at, ogom) <= Tune::kStormRingYd + 0.01f);
        }
        // Ogom against the pocket's edge (1 yd north of it): the ring point inside the pocket falls back to him.
        R::Vec2 const edge{ R::kLairPocketX1 + 1.f, -80.f };
        auto const [into, zInto] = StormLanding(arena, edge, -88.2f, DungeonKit::kPi);
        CHECK(Near(into.x, edge.x) && Near(into.y, edge.y) && Near(zInto, -88.2f));
        auto const [away, zAway] = StormLanding(arena, edge, -88.2f, 0.f);
        CHECK(Near(away.x, edge.x + Tune::kStormRingYd) && arena.Contains(away, zAway));
    }

    void TestArena()
    {
        R::Arena const arena = R::ArenaFor(R::SLOT_JAMMALAN);
        CHECK(arena.regions.size() == 3);
        // Both bosses stand in it.
        CHECK(arena.Contains({ R::kJammalanSpawn.x, R::kJammalanSpawn.y }, R::kJammalanSpawn.z));
        CHECK(arena.Contains({ R::kOgomSpawn.x, R::kOgomSpawn.y }, R::kOgomSpawn.z));
        // None of the kept packs does, nor a point 2 yd from one toward the bosses' strip.
        for (R::Vec2 const& p : kKeptPacks)
        {
            CHECK(!arena.Contains(p, kPackZ));
            CHECK(p.x < R::kLairPocketX1 - 2.f && p.x > R::kLairPocketX0 + 2.f && p.y > R::kLairPocketY0 + 2.f);
        }
        // The Scream's 15 yd run along the strip and the Consecration drag stay on it.
        CHECK(arena.Contains({ R::kJammalanSpawn.x, R::kJammalanSpawn.y - 20.f }, R::kJammalanSpawn.z));
        CHECK(arena.Contains({ R::kJammalanSpawn.x, R::kJammalanSpawn.y + 20.f }, R::kJammalanSpawn.z));
        // The south part past the corridor.
        CHECK(arena.Contains({ -480.f, -110.f }, kPackZ) && arena.Contains({ -490.f, -60.f }, kPackZ));
    }

    void TestSource()
    {
        std::string const text = ReadFile(SourceDir() / "boss_jammalan_ogom_rework.cpp");
        CHECK(!text.empty());
        // One AI for both: NoAssist before UpdateVictim in its UpdateAI (rule 29), the two script structs on it.
        {
            std::size_t const update = text.find("void UpdateAI(", text.find("struct JammalanOgomAI : public BossAI"));
            std::size_t const noAssist = text.find("SunkenTempleRework::NoAssist(me);", update);
            std::size_t const victim = text.find("UpdateVictim()", update);
            CHECK(update != std::string::npos && noAssist != std::string::npos && victim != std::string::npos);
            CHECK(noAssist < victim);
            CHECK(Has(text, "BossAI(creature, SLOT_JAMMALAN)"));
            CHECK(Has(text, "struct boss_jammalan_rework : public JammalanOgomAI"));
            CHECK(Has(text, "struct boss_ogom_rework : public JammalanOgomAI"));
            CHECK(Has(text, "JammalanOgomAI(creature, true)") && Has(text, "JammalanOgomAI(creature, false)"));
            CHECK(Has(text, "RegisterDungeonReworkCreatureAI(boss_jammalan_rework, "
                "SunkenTempleRework::kInstanceScriptName)"));
            CHECK(Has(text, "RegisterDungeonReworkCreatureAI(boss_ogom_rework, "
                "SunkenTempleRework::kInstanceScriptName)"));
        }
        CHECK(Has(text, "SunkenTempleTest::RegisterBoss(kKey, TestCommands())"));
        CHECK(Has(text, "OnBossPull(me, kKey"));
        CHECK(Has(text, "void AddSC_boss_jammalan_ogom_rework()"));
        // Slot 3 goes DONE at the second death only (rule 149); the first corpse is lootless, set on the lethal hit
        // (never in JustDied: rule 1); the survivor devours.
        CHECK(Has(text, "if (PartnerAlive())"));
        CHECK(Has(text, "me->SetLootMode(0);"));
        {
            std::size_t const died = text.find("void JustDied(Unit* killer) override");
            std::size_t const end = text.find("void DamageTaken(", died);
            CHECK(died != std::string::npos && end != std::string::npos);
            std::string const body = text.substr(died, end - died);
            CHECK(!Has(body, "SetLootMode") && !Has(body, "AddLootMode"));
            CHECK(Has(body, "other->OnPartnerDied(me);") && Has(body, "BossAI::JustDied(killer);"));
        }
        // Every bar goes through the latch (KT-ST); Mass Penance is a channel the script pulses.
        for (char const* bar : { "kSmiteBar", "kBoltBar", "kScreamBar", "kStormBar", "kDrainBar", "kEatBar" })
            CHECK(Has(text, std::string("constexpr DungeonKit::BarSpec ") + bar));
        CHECK(Has(text, "_bars.Check(me)") && Has(text, "_bars.OnSpellCast(me, spell)"));
        CHECK(Has(text, "_bars.OnSpellFailed(me, spell)"));
        CHECK(Has(text, "SPELL_PENANCE, kChannelCastFlags"));
        // One encounter owner (the lead) registers every mechanic; the descriptor's kill pick goes by EditDescriptor.
        CHECK(Has(text, "options.bossStateId = SLOT_JAMMALAN;") && Has(text, "Mechanic::TrackUnit(me, partner);"));
        CHECK(Has(text, "Mechanic::EditDescriptor(me,"));
        CHECK(!Has(text, "RegistryHit(me,") && !Has(text, "ImpactThenLinger(me,") && !Has(text, "RunOut(me,"));
        // Devoured scales the scripted hits (rule 148) and the DoTs.
        CHECK(Has(text, "DevouredPct(") && Has(text, "effect->ChangeAmount(DevouredAmount("));
        // Rule 156: one summary line at the fight's end; the arena is the cut lair.
        CHECK(Has(text, "LogSummary(me, kKey,"));
        CHECK(Has(text, "_arena(ArenaFor(SLOT_JAMMALAN), LeashOptions(kKey))"));
        // GA-M4 (rule 12): every registry shape inside the lair's bounds (the Nova's impact and linger, the Scream's
        // RunOut, the Consecration).
        CHECK(Has(text, "_bounds(FloorBounds(SLOT_JAMMALAN))") && Has(text, "linger.bounds = _bounds;"));
        CHECK(Has(text, "ref.Within(_bounds);") && Has(text, "Rider(SPELL_SCREAM_FEAR).Within(_bounds)"));
        CHECK(Has(text, "Crossable().Within(_bounds)"));
        // GA-m8: the Storm's landing through StormLanding; ruling #11 A: Hammers with the Storm's hit, no clock.
        CHECK(Has(text, "StormLanding(_room, DungeonKit::PlaneOf(me), me->GetPositionZ(), StormBearing(i, n))"));
        std::size_t const stormHit = text.find("HitEveryone(Tune::kStormPct(_heroic)");
        CHECK(stormHit != std::string::npos && text.find("Hammers(\"storm\");", stormHit) != std::string::npos);
        CHECK(!Has(text, "JoCast::Hammers, { true"));
        // GA-m7: an evade and a reset take his auras off the players and his ground looks; GA-m10: a reset out of
        // combat brings a dead partner back; GA-n6: the survivor's loot mode restored at the partner's death.
        CHECK(Has(text, "p->RemoveAurasDueToSpell(spell, me->GetGUID());") && Has(text, "me->RemoveAllDynObjects();"));
        std::size_t const reset = text.find("void Reset() override");
        std::size_t const resetEnd = text.find("void JustEngagedWith(", reset);
        std::string const resetBody = text.substr(reset, resetEnd - reset);
        CHECK(Has(resetBody, "ClearPlayerAuras();") && Has(resetBody, "RespawnPartnerIfDead();"));
        std::size_t const evade = text.find("void EnterEvadeMode(");
        CHECK(text.find("ClearPlayerAuras();", evade) < text.find("BossAI::EnterEvadeMode(why);", evade));
        CHECK(Has(text, "me->ResetLootMode();"));
    }
}

int main()
{
    TestSliceAndTags();
    TestEntryAndKey();
    TestHealth();
    TestTune();
    TestKits();
    TestLead();
    TestPick();
    TestDevoured();
    TestStormBearings();
    TestStormLanding();
    TestArena();
    TestSource();
    return Report("sunk_jammalan_ogom_test");
}
