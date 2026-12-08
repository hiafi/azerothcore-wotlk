// Host tests for GordokLogic.h (Dire Maul D15, King Gordok 11501 with Cho'Rush 14324): the spell slice and creatures,
// G1-N's drill tags, the tuning against the Build spec (docs/dungeons/dire-maul-3-north.md KG1-KG13, HM2-HM5, HM9;
// hub rulings 96, 100, 108, 111), Cho'Rush's forms and the heroic pairs (KG11, hub ruling 98), the tag team's beats
// (5 at 2.5 s; heroic 6, +1 each time, 2 s, interwoven), the King's rotation with the gained moves, Royal Whirl's
// facings, the King's damage multiplier against D11's DamageMult, the spots (the circle of section 7 #26 A, the
// trough, the judge), the lane ends inside the hall, the file pins (NoAssist, the slot, the arming, wings apart, the
// cooldown API, the test key, GordokFight.h's hooks).
#include "../src/DireMaul/GordokLogic.h"
#include "../src/DireMaul/KreegLogic.h"
#include "check.h"
#include <cmath>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>
#include <string>
#include <vector>

using namespace DireMaulGordok;
using DungeonKit::Distance;

namespace
{
    std::string ReadSource(char const* file)
    {
        std::ifstream in(std::filesystem::path(__FILE__).parent_path().parent_path() / "src" / "DireMaul" / file);
        std::stringstream text;
        text << in.rdbuf();
        return text.str();
    }

    bool Contains(std::string const& text, char const* what)
    {
        return text.find(what) != std::string::npos;
    }

    std::size_t Count(std::string const& text, char const* what)
    {
        std::size_t n = 0;
        for (std::size_t at = text.find(what); at != std::string::npos; at = text.find(what, at + 1))
            ++n;
        return n;
    }

    bool Near(float a, float b, float eps = 0.01f)
    {
        return std::fabs(a - b) <= eps;
    }

    void TestIds()
    {
        CHECK(kSpellSlice.first == 218270);
        CHECK(kSpellSlice.last == 218339);
        CHECK(kSpellLast - SPELL_TEAMWORK + 1 == kSpellCount);
        CHECK(kSpellLast <= kSpellSlice.last);
        std::set<std::uint32_t> const spells{ SPELL_TEAMWORK, SPELL_CHARGE_MARK, SPELL_CHARGE_HIT, SPELL_CHARGE_LOOK,
            SPELL_STOMP_BAR, SPELL_STOMP_HIT, SPELL_STOMP_LOOK, SPELL_LEAP_LOOK, SPELL_SETUP_TOTEM,
            SPELL_SETUP_FLAMESTRIKE, SPELL_SETUP_PAIN, SPELL_FLAMESTRIKE_HIT, SPELL_PATCH_BURN, SPELL_PATCH_LOOK,
            SPELL_PAIN, SPELL_TOTEM_ZAP, SPELL_TOTEM_LAND_LOOK, SPELL_TOTEM_HIT, SPELL_EXPLOSION_HIT,
            SPELL_EXPLOSION_LOOK, SPELL_CLEAVE_HIT, SPELL_REND, SPELL_PAIN_BURST_HIT, SPELL_SPARE_MARK,
            SPELL_BLOODLUST, SPELL_KNOCKOUT, SPELL_ANGER, SPELL_BEAT_STRUCK, SPELL_TAG_THUNDER, SPELL_TAG_PATH,
            SPELL_TAG_SPARED, SPELL_AFTERSHOCK_HIT, SPELL_WHIRL_BAR, SPELL_WHIRL_HIT, SPELL_FLAMESTRIKE_LOOK };
        CHECK(spells.size() == kSpellCount);
        for (std::uint32_t id : spells)
            CHECK(id >= kSpellSlice.first && id <= kSpellSlice.last);
        // Not D15H's slice.
        CHECK(kSpellSlice.last < DireMaulRework::kSpellsDaCourt.first);
        // Creatures: D15's part of the shared 301730-301749.
        for (std::uint32_t id : { std::uint32_t(NPC_LIGHTNING_TOTEM), std::uint32_t(NPC_FLAME_PATCH),
                 std::uint32_t(NPC_LOOK_STALKER) })
            CHECK(id >= kCreatureFirst && id <= kCreatureLast);
        CHECK(kCreatureLast + 1 == kCreatureHardModeFirst);
        CHECK(kCreatureHardModeFirst <= 301749);
        CHECK(SPELL_MORTAL_STRIKE_STOCK == 15708);
        // Kreeg's Sloshed id (D11) is the one the King reads.
        CHECK(DireMaulKreeg::SPELL_SLOSHED == 218023);
    }

    void TestTags()
    {
        // G1-N's table (STAGE-G1-N-REPORT.md, the North block 550-639).
        CHECK(TAG_CHARGE == 600);
        CHECK(TAG_WAR_STOMP == 601);
        CHECK(TAG_FLAMESTRIKE == 602);
        CHECK(TAG_FLAME_PATCH == 603);
        CHECK(TAG_TOTEM == 604);
        CHECK(TAG_THUNDER_STOMP == 605);
        CHECK(TAG_BURNING_PATH == 606);
        CHECK(TAG_PATH_FLAME == 607);
        CHECK(TAG_PATCH_BURST == 608);
        CHECK(TAG_SPARE_CHARGE == 609);
        CHECK(TAG_SPARE_CLEAVE == 610);
        CHECK(TAG_PAIN_BURST == 611);
        CHECK(TAG_TAG_SPREAD == 612);
        CHECK(TAG_SET_UP == 613);
        CHECK(TAG_TRIPLE_CHARGE == 617);
        CHECK(TAG_AFTERSHOCK == 618);
        CHECK(TAG_ROYAL_WHIRL == 619);
        CHECK(TAG_KING_LEAP == 623);
    }

    void TestTuning()
    {
        // Health (s3.6; hub rulings 100, 111).
        CHECK(Tune::kKingHealth(Tier::Normal) == 220000);
        CHECK(Tune::kKingHealth(Tier::Heroic) == 350000);
        CHECK(Tune::kKingHealth(Tier::HardMode) == 460000);
        CHECK(Tune::kChoRushHealth(false) == 40000);
        CHECK(Tune::kChoRushHealth(true) == 65000);
        CHECK(Tune::kTotemHealth(false) == 3000);
        CHECK(Tune::kTotemHealth(true) == 5000);
        // KG1: 20 a move, fills in about 21 s (a King's move every 10 s, a set-up every 7 s).
        CHECK(Tune::kTeamworkMax == 100 && Tune::kTeamworkPerMove == 20);
        float const perSec = 20.f / (Tune::kKingMoveGapMs / 1000.f) + 20.f / (Tune::kSetUpGapMs / 1000.f);
        CHECK(Near(100.f / perSec, 20.6f, 0.2f));
        // KG2 / KG3 / HM2.
        CHECK(Tune::kFirstMoveMs == 6000 && Tune::kKingMoveGapMs == 10000);
        CHECK(Tune::kChargeMarkMs == 2000 && Near(Tune::kChargeWidthYd, 6.f));
        CHECK(Near(Tune::kChargePct(Tier::Normal), 50.f) && Near(Tune::kChargePct(Tier::Heroic), 70.f)
            && Near(Tune::kChargePct(Tier::HardMode), 80.f));
        CHECK(Tune::kStompCastMs == 3000 && Near(Tune::kStompRadiusYd, 10.f));
        CHECK(Near(Tune::kStompPct(Tier::Normal), 60.f) && Near(Tune::kStompPct(Tier::Heroic), 80.f)
            && Near(Tune::kStompPct(Tier::HardMode), 90.f));
        // Every hard mode value at or above heroic (the shared rule).
        CHECK(Tune::kChargePct(Tier::HardMode) >= Tune::kChargePct(Tier::Heroic));
        CHECK(Tune::kStompPct(Tier::HardMode) >= Tune::kStompPct(Tier::Heroic));
        CHECK(Tune::kKingHealth(Tier::HardMode) >= Tune::kKingHealth(Tier::Heroic));
        CHECK(Tune::kHardModeBeatPct >= Tune::kBeatPct(true));
        // KG4.
        CHECK(Tune::kStrikeMinMs == 9000 && Tune::kStrikeMaxMs == 14000);
        // KG5-KG7.
        CHECK(Tune::kSetUpGapMs == 7000 && Tune::kSetUpCastMs == 2000);
        CHECK(Near(Tune::kTotemZapPct(false), 10.f) && Near(Tune::kTotemZapPct(true), 15.f));
        CHECK(Tune::kTotemZapMs == 3000);
        CHECK(Near(Tune::kFlamestrikePct(false), 50.f) && Near(Tune::kFlamestrikePct(true), 70.f));
        CHECK(Near(Tune::kPatchPct(false), 20.f) && Near(Tune::kPatchPct(true), 30.f));
        CHECK(Tune::kPainHundredths == 1500 && Tune::kPainHeroicHundredths == 2000);
        // KG8-KG13.
        CHECK(Tune::kTagWarnMs == 4000);
        CHECK(Near(Tune::kBeatPct(false), 60.f) && Near(Tune::kBeatPct(true), 80.f));
        CHECK(Near(Tune::kThunderRadiusYd, 10.f) && Near(Tune::kTotemRadiusYd, 8.f));
        CHECK(Near(Tune::kPathFlameRadiusYd, 6.f) && Tune::kPathFlameWarnMs == 1500);
        CHECK(Near(Tune::kExplosionRadiusYd, 10.f) && Near(Tune::kCleaveLengthYd, 10.f));
        CHECK(Near(Tune::kPainBurstRadiusYd, 8.f));
        CHECK(Near(Tune::kPainBurstPct(false), 30.f) && Near(Tune::kPainBurstPct(true), 50.f));
        CHECK(Tune::kRendMs == 10000 && Tune::kRendHundredths == 400 && Tune::kRendHeroicHundredths == 600);
        CHECK(Tune::kBloodlustPct(false) == 30 && Tune::kBloodlustPct(true) == 50 && Tune::kBloodlustMs == 15000);
        CHECK(Tune::kKnockoutMs == 15000);
        CHECK(Near(Tune::kAngerPerKnockoutPct(false), 20.f) && Near(Tune::kAngerPerKnockoutPct(true), 25.f));
        // HM3-HM5, HM9.
        CHECK(Tune::kTripleLanes == 3 && Tune::kTripleGapMs == 1000);
        CHECK(Tune::kAftershockDelayMs == 2000 && Near(Tune::kAftershockInnerYd, 10.f)
            && Near(Tune::kAftershockOuterYd, 35.f));
        CHECK(Tune::kWhirlCastMs == 2000 && Tune::kWhirlStepMs == 1500 && Tune::kWhirlCones == 4);
        CHECK(Tune::kLeapWarnMs == 2000 && Near(Tune::kLeapRadiusYd, 10.f));
        // Rule 24: every warning at or above the floor.
        for (std::uint32_t warn : { Tune::kChargeMarkMs, Tune::kStompCastMs, Tune::kPathFlameWarnMs,
                 Tune::kBeatIntervalMs(false), Tune::kBeatIntervalMs(true), Tune::kWhirlStepMs, Tune::kWhirlCastMs,
                 Tune::kLeapWarnMs, Tune::kSetUpCastMs })
            CHECK(warn >= DireMaulRework::kWarningFloorMs);
    }

    void TestForms()
    {
        CHECK(NextForm(Form::Shaman) == Form::Mage);
        CHECK(NextForm(Form::Mage) == Form::Priest);
        CHECK(NextForm(Form::Priest) == Form::Shaman);
        // Heroic pairs: Shaman and Mage, Mage and Priest, Priest and Shaman.
        CHECK(PairAt(0).first == Form::Shaman && PairAt(0).second == Form::Mage);
        CHECK(PairAt(1).first == Form::Mage && PairAt(1).second == Form::Priest);
        CHECK(PairAt(2).first == Form::Priest && PairAt(2).second == Form::Shaman);
        CHECK(PairAt(3).first == Form::Shaman);
        // Set-up casts alternate on heroic, stay on normal.
        CHECK(SetUpForm(false, Form::Priest, 0, 0) == Form::Priest);
        CHECK(SetUpForm(false, Form::Priest, 0, 1) == Form::Priest);
        CHECK(SetUpForm(true, Form::Priest, 1, 0) == Form::Mage);
        CHECK(SetUpForm(true, Form::Priest, 1, 1) == Form::Priest);
        CHECK(SetUpForm(true, Form::Priest, 1, 2) == Form::Mage);
        // The stock equipment rows by phase (1 mage, 2 priest, 3 shaman) and WP-V's displays.
        CHECK(kFormEquipment[Index(Form::Mage)] == 1);
        CHECK(kFormEquipment[Index(Form::Priest)] == 2);
        CHECK(kFormEquipment[Index(Form::Shaman)] == 3);
        CHECK(kFormDisplays[Index(Form::Mage)] == 11537);
        CHECK(kFormDisplays[Index(Form::Shaman)] == 11562);
        CHECK(kFormDisplays[Index(Form::Priest)] == 11532);
        CHECK(kFormSetUps[Index(Form::Shaman)] == SPELL_SETUP_TOTEM);
        CHECK(kFormSetUps[Index(Form::Mage)] == SPELL_SETUP_FLAMESTRIKE);
        CHECK(kFormSetUps[Index(Form::Priest)] == SPELL_SETUP_PAIN);
        // The Lines: No One Spared is Cho'Rush first.
        CHECK(ChoRushYellsFirst(Form::Priest));
        CHECK(!ChoRushYellsFirst(Form::Shaman) && !ChoRushYellsFirst(Form::Mage));
        CHECK(SAY_KING_AGGRO == 0 && SAY_CHORUSH_KING_DEAD == 0);
    }

    void TestBeats()
    {
        for (std::uint32_t i = 0; i < 6; ++i)
            CHECK(BeatCount(false, i) == 5);
        CHECK(BeatCount(true, 0) == 6);
        CHECK(BeatCount(true, 1) == 7);
        CHECK(BeatCount(true, 2) == 8);
        CHECK(BeatCount(true, 1000) == Tune::kBeatCeiling);
        CHECK(Tune::kBeatIntervalMs(false) == 2500 && Tune::kBeatIntervalMs(true) == 2000);
        CHECK(TagTeamMs(false, 5) == 16500);
        CHECK(TagTeamMs(true, 6) == 16000);
        // Interwoven: a stomp, a charge, a stomp, a charge (pair 0: Shaman then Mage).
        CHECK(BeatForm(true, Form::Shaman, 0, 0) == Form::Shaman);
        CHECK(BeatForm(true, Form::Shaman, 0, 1) == Form::Mage);
        CHECK(BeatForm(true, Form::Shaman, 0, 2) == Form::Shaman);
        for (std::uint32_t b = 0; b < 5; ++b)
            CHECK(BeatForm(false, Form::Priest, 2, b) == Form::Priest);
        // Alternate path beats burst.
        CHECK(PatchesBurst(0) && !PatchesBurst(1) && PatchesBurst(2) && !PatchesBurst(3) && PatchesBurst(4));
        // A player a beat in turn, from a random start.
        std::vector<std::size_t> const order = BeatOrder(5, 2);
        CHECK(order.size() == 5 && order[0] == 2 && order[3] == 0 && order[4] == 1);
        CHECK(Tune::kStruckMs < Tune::kBeatIntervalMs(true));
    }

    void TestRotation()
    {
        CHECK(RotationMove(0, 0) == KING_MOVE_CHARGE);
        CHECK(RotationMove(1, 0) == KING_MOVE_STOMP);
        CHECK(RotationMove(2, 0) == KING_MOVE_CHARGE);
        std::uint32_t const triple = MoveBit(KING_MOVE_TRIPLE_CHARGE);
        CHECK(RotationMove(0, triple) == KING_MOVE_TRIPLE_CHARGE);
        CHECK(RotationMove(1, triple) == KING_MOVE_STOMP);
        std::uint32_t const all = triple | MoveBit(KING_MOVE_AFTERSHOCK) | MoveBit(KING_MOVE_ROYAL_WHIRL);
        CHECK(RotationMove(0, all) == KING_MOVE_TRIPLE_CHARGE);
        CHECK(RotationMove(1, all) == KING_MOVE_STOMP);
        CHECK(RotationMove(2, all) == KING_MOVE_ROYAL_WHIRL);
        CHECK(RotationMove(3, all) == KING_MOVE_TRIPLE_CHARGE);
        CHECK(Gainable(KING_MOVE_TRIPLE_CHARGE) && Gainable(KING_MOVE_AFTERSHOCK) && Gainable(KING_MOVE_ROYAL_WHIRL));
        CHECK(!Gainable(KING_MOVE_CHARGE) && !Gainable(KING_MOVE_STOMP) && !Gainable(KING_MOVE_LEAP_STOMP));
        CHECK(std::string(kKingMoveNames[KING_MOVE_STOMP_LOOK]) == "stomp-look");
    }

    void TestWhirl()
    {
        float constexpr kPi = 3.14159265f;
        CHECK(RoyalWhirlMs() == 6500);
        // Four cones a quarter turn apart.
        CHECK(Near(WhirlFacing(0.f, 0, 1), kPi / 2.f, 0.001f));
        CHECK(Near(WhirlFacing(0.f, 0, 2), kPi, 0.001f));
        // Each step turns 45 degrees the same way; facings stay in [0, 2 pi).
        CHECK(Near(WhirlFacing(0.f, 1, 0), kPi / 4.f, 0.001f));
        CHECK(Near(WhirlFacing(0.f, 2, 0), kPi / 2.f, 0.001f));
        for (std::uint32_t s = 0; s < Tune::kWhirlSteps; ++s)
            for (std::uint32_t c = 0; c < Tune::kWhirlCones; ++c)
            {
                float const f = WhirlFacing(5.f, s, c);
                CHECK(f >= 0.f && f < 2.f * kPi + 0.0001f);
            }
        // Gaps to stand in: four 45 degree cones leave half the circle.
        CHECK(Tune::kWhirlCones * Tune::kWhirlConeDeg <= 180.f);
    }

    void TestDamage()
    {
        CHECK(Near(KingDamageMult(0.f, 0), 1.f));
        for (std::uint32_t n = 0; n < 6; ++n)
            CHECK(Near(KingDamageMult(0.f, n), DireMaulKreeg::DamageMult(n), 0.0001f));
        CHECK(Near(KingDamageMult(20.f, 2), 1.2f * 1.3f, 0.0001f));
        CHECK(Near(AngerPct(1, false, 0.f), 20.f));
        CHECK(Near(AngerPct(2, true, 0.f), 50.f));
        CHECK(Near(AngerPct(0, true, 30.f), 30.f));
        CHECK(Near(AngerPct(1000, true, 0.f), float(Tune::kAngerCeilingPct)));
        CHECK(Near(AngerPct(0, false, -5.f), 0.f));
    }

    void TestSpots()
    {
        Vec2 const king = DireMaulRework::kBossSpawnPoints[DireMaulRework::BOSS_GORDOK].XY();
        Vec2 const cho = DireMaulRework::kChoRushSpawn.XY();
        CHECK(InHall(king, 37.32f));
        CHECK(InHall(cho, 37.4f));
        CHECK(Distance(king, kHallCenter) < 6.f);
        // Section 7 #26 A: the circle at (832.5, 483.0), 35 yd; the trough stays outside.
        CHECK(Near(kCircleCenter.x, 832.5f) && Near(kCircleCenter.y, 483.f));
        CHECK(Near(kCircleRadiusYd, 35.f) && Near(kCircleBotBoundYd, 34.f));
        CHECK(Distance(Vec2{ 872.8f, 490.f }, kCircleCenter) > kCircleRadiusYd);
        // The circle inside the ring with the columns.
        CHECK(Distance(kCircleCenter, kHallCenter) + kCircleRadiusYd <= kHallRadiusYd);
        // The judge steps back: outside the circle, inside the hall.
        CHECK(Distance(kJudgeSpot, kCircleCenter) > kCircleRadiusYd);
        CHECK(Distance(kJudgeSpot, kHallCenter) < kHallRadiusYd);
        // Lane ends: 20 yd past the player, held 1 yd inside the hall.
        Vec2 const e = LaneEnd(Vec2{ 824.f, 484.f }, Vec2{ 834.f, 484.f }, 20.f);
        CHECK(Near(e.x, 854.f) && Near(e.y, 484.f));
        Vec2 const far = LaneEnd(Vec2{ 824.f, 484.f }, Vec2{ 870.f, 484.f }, 20.f);
        CHECK(Distance(far, kHallCenter) <= kHallRadiusYd - 1.f + 0.01f);
        Vec2 const same = LaneEnd(Vec2{ 824.f, 484.f }, Vec2{ 824.f, 484.f }, 20.f);
        CHECK(Near(same.x, 824.f) && Near(same.y, 484.f));
    }

    void TestLatch()
    {
        ThresholdLatch latch;
        latch.Arm({ 25.f, 75.f, 50.f });
        CHECK(latch.Crossed(80.f).empty());
        std::vector<float> const a = latch.Crossed(49.f);
        CHECK(a.size() == 2 && Near(a[0], 75.f) && Near(a[1], 50.f));
        CHECK(latch.Left() == 1);
        latch.Clear();
        CHECK(latch.Crossed(1.f).empty());
    }

    void TestFilePins()
    {
        std::string const boss = ReadSource("boss_king_gordok_rework.cpp");
        std::string const fight = ReadSource("GordokFight.h");
        CHECK(!boss.empty() && !fight.empty());
        // Rule 29: every AI of the file calls it first.
        CHECK(Count(boss, "DireMaulRework::NoAssist(me);") >= 3);
        CHECK(Contains(boss, "BossAI(creature, BOSS_GORDOK)"));
        CHECK(Contains(boss, "BossAI::JustEngagedWith(who)"));
        CHECK(!Contains(boss, "_JustEngagedWith()"));
        CHECK(Contains(boss, "IsHardModePull(instance, SECTION_NORTH)"));
        CHECK(Contains(boss, "OnBossPull(me, kKey, _hardMode)"));
        CHECK(Contains(boss, "me->SetFullHealth();"));      // rule 47
        CHECK(Contains(boss, "LeashOptions(kKey)"));
        CHECK(Contains(boss, "DireMaulTest::RegisterBoss(\"gordok\""));
        CHECK(Contains(boss, "void AddSC_boss_king_gordok_rework()"));
        CHECK(Contains(boss, "RegisterDungeonReworkCreatureAI(npc_dm_chorush_the_observer"));
        CHECK(Contains(boss, "RegisterDungeonReworkCreatureAI(npc_dm_gordok_lightning_totem"));
        // The instance credits Cho'Rush and writes the kill slot and chests: the boss never does.
        CHECK(!Contains(boss, "CreditChoRush"));
        CHECK(!Contains(boss, "BOSS_DA_COURT"));
        CHECK(!Contains(boss, "GO_GORDOK_TRIBUTE"));
        // Wings apart (ruling 12).
        CHECK(!Contains(boss, "SECTION_EAST") && !Contains(boss, "SECTION_WEST"));
        // The hard mode package's registry and hooks.
        CHECK(Contains(boss, "DireMaulGordok::RegisterGordokHardMode"));
        CHECK(Contains(boss, "DireMaulGordok::FindGordokFight"));
        CHECK(Contains(fight, "virtual void OnKingMove("));
        CHECK(Contains(fight, "virtual uint32 KingMove("));
        CHECK(Contains(fight, "virtual bool GainMove("));
        CHECK(Contains(fight, "virtual void SetKingTargetable("));
        CHECK(Contains(fight, "BossMechanics::SpotBounds GordokCircleBounds();"));
        // The upstream SpellHistory port: no removed cooldown API.
        for (char const* api : { "HasSpellCooldown", "AddSpellCooldown", "RemoveSpellCooldown", "ModifySpellCooldown",
                 "GetSpellCooldownDelay", "_AddCreatureSpellCooldown", "RemoveAllSpellCooldown",
                 "ProhibitSpellSchool", "GetSpellCooldownMap" })
            CHECK(!Contains(boss, api));
        // D11's request: the King's hits read Sloshed.
        CHECK(Contains(boss, "218023"));
        // F-1f fixes (STAGE-R-1-GK). A method's body: its signature to the next closing brace at member depth.
        auto body = [&boss](char const* signature)
        {
            std::size_t const at = boss.find(signature);
            if (at == std::string::npos)
                return std::string();
            std::size_t const end = boss.find("\n    }\n", at);
            return boss.substr(at, end == std::string::npos ? std::string::npos : end - at);
        };
        // M-1: the hold ends a running Royal Whirl (its cones canceled, unrooted); the leap refuses while he whirls.
        std::string const hold = body("void HoldKing(bool hold) override");
        CHECK(Contains(hold, "if (hold && _whirl.active)") && Contains(hold, "EndWhirl(\"hold\");"));
        std::string const endWhirl = body("void EndWhirl(char const* why)");
        CHECK(Contains(endWhirl, "Mechanic::Cancel(me, handle);") && Contains(endWhirl, "SPELL_WHIRL_BAR")
            && Contains(endWhirl, "me->SetControlled(false, UNIT_STATE_ROOT);"));
        CHECK(Contains(body("void WhirlStep(uint32 warnMs)"), "_whirl.cones.push_back(ref.Handle());"));
        std::string const leap = body("uint32 LeapStomp(ObjectGuid wanted)");
        CHECK(Contains(leap, "if (_whirl.active)") && leap.find("if (_whirl.active)") < leap.find("LeapTo(spot);"));
        // N-1: before the engage, a lethal blow on Cho'Rush leaves him at 1 health.
        std::string const choHit = body("void ChoRushDamaged(Creature* cho, uint32& damage)");
        CHECK(Contains(choHit, "if (!_engaged)") && Contains(choHit, "cho->GetHealth() - 1"));
        // N-2: the lane forms' charges start from the warned lane's start.
        CHECK(Contains(boss, "ChargeFrom(p.from, p.end);") && Contains(boss, "ChargeFrom(p.from, p.spot);"));
        CHECK(!Contains(boss, "ChargeTo(p.end);") && !Contains(boss, "ChargeTo(p.spot);"));
        CHECK(Contains(body("void ChargeFrom(Position const& from, Position const& at)"), "NearTeleportTo("));
        // N-3: Cho'Rush's helper summons Mizzle after a reload with the King DONE (once, when none is in the hall).
        std::string const kingDead = body("void ApplyKingDead()");
        CHECK(Contains(kingDead, "FindNearestCreature(NPC_MIZZLE")
            && Contains(kingDead, "SummonCreature(NPC_MIZZLE, kMizzleX"));
        // N-4: his own look and weapons after the fight.
        std::string const restore = body("void RestoreChoRush(bool won)");
        CHECK(Contains(restore, "cho->DeMorph();") && Contains(restore, "GetOriginalEquipmentId()"));
        // The S0 list names this file.
        bool listed = false;
        for (char const* f : DireMaulRework::kBossFiles)
            listed = listed || std::string(f) == "boss_king_gordok_rework.cpp";
        CHECK(listed);
    }
}

int main()
{
    TestIds();
    TestTags();
    TestTuning();
    TestForms();
    TestBeats();
    TestRotation();
    TestWhirl();
    TestDamage();
    TestSpots();
    TestLatch();
    TestFilePins();
    return Report("dire_maul_gordok_test");
}
