// Host tests for HakkarHardModeLogic.h (Zul'Gurub D10H, Aspects): the slots, key, slice, creatures, texts and tags
// against ZulGurubRework.h and D10's HakkarLogic.h; hard mode at least heroic; the drink order of the loa and which
// course runs when; the soak window each drink asks for; rule 30's beat table; Venom's clock, the Gaze, the Oath; the
// dive lanes on the deck; the Marks' pick; the reward ladder (rulings 12, 13; Df-22, Df-23).
#include "../src/ZulGurub/HakkarHardModeLogic.h"
#include "check.h"
#include <cmath>
#include <cstring>

using namespace ZulGurubRework;
using namespace ZgHakkarHardMode;

namespace
{
    std::uint32_t Bit(std::uint32_t loa)
    {
        return 1u << loa;
    }

    // A fixed sequence for the picks (no shuffle: rand returns 0, so the swap walks the vector down).
    std::uint32_t NoRand(std::uint32_t)
    {
        return 0;
    }
}

int main()
{
    // ---- slots, key, ids ----
    CHECK(kBossSlot == DATA_HAKKAR);
    CHECK(kKillSlot == HardModeKillSlot(DATA_HAKKAR));
    CHECK(IsHardModeKillSlot(kKillSlot));
    CHECK(HardModeBoss(kKillSlot) == DATA_HAKKAR);
    CHECK(std::strcmp(kKey, kHardModeKeys[kKillSlot - kHardModeSlotBase]) == 0);
    CHECK(kSpellSlice.first == 216260u && kSpellSlice.last == 216329u);
    CHECK(SPELL_SHRIEK_BAR == kSpellSlice.first);
    CHECK(SPELL_FED == kSpellSlice.first + kSpellCount - 1);
    CHECK(SPELL_FED <= kSpellSlice.last);
    CHECK(ZgHakkar::kSpellSlice.last < kSpellSlice.first);         // D10's slice sits below
    CHECK(NPC_SPAWN_OF_SHADRA == 301493u);
    CHECK(NPC_SPAWN_OF_SHADRA == ZgHakkar::kHardModeCreatureFirst);
    CHECK(NPC_HIREEK_SHADE == NPC_SPAWN_OF_SHADRA + kCreatureCount - 1);
    CHECK(NPC_HIREEK_SHADE <= kCreatureRange.last);
    CHECK(GO_LADDER_CHEST == 301426u);
    CHECK(kFirstText == ZgHakkar::kLastText + 1);
    CHECK(LoaText(LOA_HIREEK) == 14 && LoaText(LOA_BETHEKK) == 18);
    CHECK(TEXT_SHRIEK == LoaText(LOA_BETHEKK) + 1);
    CHECK(kLastText == TEXT_FEAST);
    // Tags in Hakkar's block (390 + 2 x the HK number), not D10's own.
    CHECK(TAG_SHRIEK == 390u + 2u * 9u);
    CHECK(TAG_DIVE == 390u + 2u * 10u && TAG_WAKE == TAG_DIVE + 1);
    CHECK(TAG_BURST == 390u + 2u * 17u);
    for (std::uint32_t tag : { TAG_SHRIEK, TAG_DIVE, TAG_WAKE, TAG_BURST })
    {
        CHECK(tag >= ZgHakkar::kFirstTag && tag <= ZgHakkar::kLastTag);
        CHECK(tag != ZgHakkar::TAG_KILL_SPOT && tag != ZgHakkar::TAG_POOLS && tag != ZgHakkar::TAG_CORRUPTED);
    }
    // The ladder's two lists sit in the zul_gurub loot_reference block (1700902-1700959).
    CHECK(kLadderHeroicListRef >= 1700902u && kLadderHeroicListRef <= 1700959u);
    CHECK(kLadderHardModeListRef >= 1700902u && kLadderHardModeListRef <= 1700959u);
    CHECK(kLadderHeroicListRef != kLadderHardModeListRef);

    // ---- hard mode at least heroic; the units as Mar'li's and Arlokk's ----
    CHECK(Tune::kHealthPerPlayer == 1055000u);
    CHECK(Tune::kHealthPerPlayer >= ZgHakkar::Tune::kHeroicHealthPerPlayer);
    CHECK(Tune::kSonHealthPerPlayer == 5500u);
    CHECK(Tune::kSonHealthPerPlayer > ZgHakkar::Tune::kHeroicSonHealthPerPlayer);
    CHECK(Tune::kBroodHealth == ZgMarli::Tune::kSpawnHealth);
    CHECK(Tune::kCocoonHealth == ZgMarli::Tune::kCocoonHealth);
    CHECK(Tune::kDraggerHealth == ZgMarli::Tune::kSpawnHealth);
    CHECK(Tune::kProwlerHealth == ZgArlokk::Tune::kProwlerHealth);
    CHECK(Tune::kBurstPct >= ZgArlokk::Tune::kBurstPct);
    // Rule 26: every growth and counter has a ceiling.
    CHECK(Tune::kFumesMaxStacks > 0 && Tune::kFumesMaxStacks <= 255);
    CHECK(Tune::kVenomMaxStacks > 0 && Tune::kVenomMaxStacks <= 255);
    CHECK(Tune::kLacerateMaxStacks > 0 && Tune::kLacerateMaxStacks <= 255);
    CHECK(Tune::kFedMaxStacks > 0 && Tune::kFedMaxStacks <= 255);
    // A whole cycle hidden in a pool reaches Venom's ceiling and no further.
    CHECK(ZgHakkar::Tune::kCycleMs / Tune::kVenomEveryMs == Tune::kVenomMaxStacks);

    // ---- the drink order ----
    std::uint32_t const all = kAspectMaskAll;
    CHECK(LoaAtDrink(all, 1) == LOA_HIREEK);
    CHECK(LoaAtDrink(all, 2) == LOA_HETHISS);
    CHECK(LoaAtDrink(all, 3) == LOA_SHADRA);
    CHECK(LoaAtDrink(all, 4) == LOA_SHIRVALLAH);
    CHECK(LoaAtDrink(all, 5) == LOA_BETHEKK);
    CHECK(LoaAtDrink(all, 6) == kLoaCount);
    CHECK(LoaAtDrink(all, 0) == kLoaCount);
    std::uint32_t const two = Bit(LOA_HETHISS) | Bit(LOA_BETHEKK);
    CHECK(LoaAtDrink(two, 1) == LOA_HETHISS);
    CHECK(LoaAtDrink(two, 2) == LOA_BETHEKK);
    CHECK(LoaAtDrink(two, 3) == kLoaCount);
    CHECK(DrinkOfLoa(two, LOA_HIREEK) == 0);
    CHECK(DrinkOfLoa(two, LOA_HETHISS) == 1 && DrinkOfLoa(two, LOA_BETHEKK) == 2);
    for (std::uint32_t loa = 0; loa < kLoaCount; ++loa)
    {
        CHECK(DrinkOfLoa(all, loa) == loa + 1);
        CHECK(LoaAtDrink(all, DrinkOfLoa(all, loa)) == loa);
    }
    // With five aspects the first cycle is the heroic's; from 5:00 every course runs in every cycle.
    for (std::uint32_t loa = 0; loa < kLoaCount; ++loa)
    {
        CHECK(!CourseInCycle(all, 0, loa, 0));
        CHECK(CourseInCycle(all, 0, loa, 5));
        CHECK(CourseInCycle(all, 0, loa, 9));
    }
    CHECK(CourseInCycle(all, 0, LOA_HIREEK, 1) && !CourseInCycle(all, 0, LOA_HETHISS, 1));
    CHECK(!CourseInCycle(two, 0, LOA_HIREEK, 9));       // a bound loa never runs
    CHECK(CourseInCycle(two, Bit(LOA_BETHEKK), LOA_BETHEKK, 0));     // the GM's `loa`
    // The Serpent's Blood acts at the drinks after the one that drank Hethiss.
    CHECK(!CourseAtDrink(all, 0, LOA_HETHISS, 2));
    CHECK(CourseAtDrink(all, 0, LOA_HETHISS, 3));
    CHECK(CourseAtDrink(two, 0, LOA_HETHISS, 2));

    // ---- the soak window each drink asks for ----
    {
        DrinkRule const none = DrinkRuleFor(Bit(LOA_HIREEK), 0, 1);
        CHECK(none.leadMs == ZgHakkar::Tune::kSoakLeadMs && none.outByMs == 0 && !none.holdersStay);
        DrinkRule const early = DrinkRuleFor(all, 0, 2);       // Venom (the mark), no Serpent yet
        CHECK(early.leadMs == Tune::kVenomLeadMs && early.outByMs == 0 && early.holdersStay);
        DrinkRule const late = DrinkRuleFor(all, 0, 6);        // both courses: the Marks step out
        CHECK(late.leadMs == Tune::kVenomLeadMs && late.outByMs == Tune::kSerpentOutByMs && !late.holdersStay);
        // BM-Z3 question 5: never below its model's 4.6 s worst walk; the window still opens.
        CHECK(Tune::kVenomLeadMs >= 4600 && Tune::kVenomLeadMs > Tune::kSerpentOutByMs);
        Window const w = SoakWindow(late);
        CHECK(w.from == 55000 && w.to == 58500);
    }

    // ---- the cycle's beats ----
    {
        std::vector<HmBeatAt> const beats = HmCycleBeats();
        CHECK(beats.size() == kHmBeatCount);
        for (std::size_t i = 1; i < beats.size(); ++i)
            CHECK(beats[i - 1].offsetMs <= beats[i].offsetMs);
        CHECK(beats[0].beat == HmBeat::Shriek && beats[0].offsetMs == 5000);
        CHECK(beats[1].beat == HmBeat::DiveFirst && beats[1].offsetMs + DiveLeadMs() == 15000);
        CHECK(beats[2].beat == HmBeat::Wrap && beats[2].offsetMs == 30000);
        CHECK(beats[3].beat == HmBeat::DiveSecond && beats[3].offsetMs + DiveLeadMs() == 35000);
        for (HmBeatAt const& b : beats)
            CHECK(std::strcmp(HmBeatName(b.beat), "?") != 0);
        // The Shriek is a mark (every cycle, the first too); the dives and the wrap are courses.
        CHECK(HmBeatDue(HmBeat::Shriek, all, 0, 0));
        CHECK(!HmBeatDue(HmBeat::Shriek, two, 0, 3));
        CHECK(!HmBeatDue(HmBeat::DiveFirst, all, 0, 0) && HmBeatDue(HmBeat::DiveFirst, all, 0, 1));
        CHECK(!HmBeatDue(HmBeat::Wrap, all, 0, 2) && HmBeatDue(HmBeat::Wrap, all, 0, 3));
    }

    // ---- rule 30: when do the beats meet ----
    {
        Window const shriek = ShriekWindow();
        Window const warn1 = DiveWarnWindow(Tune::kDiveStrikeFirstMs);
        Window const warn2 = DiveWarnWindow(Tune::kDiveStrikeSecondMs);
        Window const wake1 = WakeWindow(Tune::kDiveStrikeFirstMs);
        Window const wake2 = WakeWindow(Tune::kDiveStrikeSecondMs);
        // The Shriek lands inside the drink (by design: SPEC "Schedule"), never on a dive.
        CHECK(Overlaps(shriek, DrinkWindow()));
        CHECK(!Overlaps(shriek, warn1) && !Overlaps(shriek, warn2));
        // The dives warn after the drink and apart; the first wake is out before the wrap, the second before the
        // pledge (52 s) and every soak window.
        CHECK(!Overlaps(warn1, DrinkWindow()) && !Overlaps(warn1, warn2));
        CHECK(wake1.to <= Tune::kWrapAtMs);
        CHECK(wake2.to <= ZgHakkar::Tune::kPledgeAtMs);
        CHECK(!Overlaps(wake2, SoakWindow(DrinkRuleFor(all, 0, 6))));
        CHECK(!Overlaps(wake2, SoakWindow(DrinkRule{})));
        // The second dive warns after the wrap's drag starts (no lane on a cocoon the moment it closes).
        CHECK(warn2.from >= Tune::kWrapAtMs + Tune::kDragDelayMs);
        // The Marks pass at 10 and 40 s of a cycle: off the drink, the wrap and both strikes.
        for (std::uint32_t c = 0; c < 4; ++c)
        {
            std::uint32_t const p1 = NextMarkPassMs(c * ZgHakkar::Tune::kCycleMs);
            std::uint32_t const off = ZgHakkar::OffsetIn(p1);
            CHECK(off == 10000 || off == 40000);
            CHECK(off != Tune::kWrapAtMs && off != Tune::kDiveStrikeFirstMs && off != Tune::kDiveStrikeSecondMs);
        }
        CHECK(NextMarkPassMs(0) == 10000 && NextMarkPassMs(10000) == 40000 && NextMarkPassMs(39999) == 40000);
        CHECK(NextMarkPassMs(40000) == 70000);
    }

    // ---- Venom's clock ----
    {
        VenomClock v;
        CHECK(v.Add(1000) == 0 && v.Add(1000) == 0 && v.Add(1000) == 1);
        CHECK(v.Add(1000) == 0 && v.ms == 1000);
        CHECK(v.Add(5000) == 2);
    }

    // ---- the Gaze ----
    CHECK(GazeStep(0, 3) == 3);
    CHECK(GazeStep(98, 3) == Tune::kGazeMax);
    CHECK(GazeStep(10, 0) == 9);
    CHECK(GazeStep(0, 0) == 0);
    CHECK(SecondsToFeast(0, 3) == 34);
    CHECK(SecondsToFeast(0, 1) == 100);
    CHECK(SecondsToFeast(50, 0) == 0);
    // An 8 s drink with all three Marks out climbs 24: a Feast takes five such drinks at least.
    CHECK(GazeStep(0, Tune::kGazeMarks) * (ZgHakkar::Tune::kDrinkMs / 1000) == 24);

    // ---- the Oath ----
    {
        std::vector<OathMember> oath{ { 1, 0, false, 0 }, { 2, 0, false, 0 }, { 3, 0, false, 0 }, { 4, 1, true, 0 } };
        CHECK(JudgeOath(oath, 0, 1000) == OathVerdict::Holding);
        oath[0].fallen = true;
        oath[0].fallenAt = 1000;
        CHECK(JudgeOath(oath, 0, 5000) == OathVerdict::Holding);
        std::vector<std::uint64_t> rise;
        CHECK(JudgeOath(oath, 0, 11000, &rise) == OathVerdict::Rise);
        CHECK(rise.size() == 1 && rise[0] == 1);
        oath[1].fallen = true;
        oath[1].fallenAt = 9000;
        oath[2].fallen = true;
        oath[2].fallenAt = 10500;
        CHECK(JudgeOath(oath, 0, 10500) == OathVerdict::Kept);          // all three within 10 s
        CHECK(JudgeOath(oath, 1, 0) == OathVerdict::Kept);              // a wave of one
        CHECK(JudgeOath(oath, 7, 0) == OathVerdict::Holding);           // no such wave
    }

    // ---- the dive lanes on the deck ----
    {
        int good = 0;
        for (int deg = 0; deg < 360; deg += 15)
        {
            float const b = float(deg) * 3.14159265f / 180.f;
            float const yd = LaneOnDeckYd(ZgHakkar::kSpawn.x, ZgHakkar::kSpawn.y, b, Tune::kDiveLengthYd,
                Tune::kDiveEdgeInsetYd);
            CHECK(yd >= 0.f && yd <= Tune::kDiveLengthYd);
            if (yd > 0.f)
            {
                float const x = ZgHakkar::kSpawn.x + std::cos(b) * yd;
                float const y = ZgHakkar::kSpawn.y + std::sin(b) * yd;
                CHECK(ZgHakkar::OnDeck(x, y));
                CHECK(ZgHakkar::EdgeDistance(x, y) >= Tune::kDiveEdgeInsetYd);
                ++good;
            }
        }
        CHECK(good >= 12);      // most bearings from his spawn give a charge
        // A lane off the deck from outside it: nothing.
        CHECK(LaneOnDeckYd(-11700.f, -1500.f, 0.f, Tune::kDiveLengthYd, Tune::kDiveEdgeInsetYd) == 0.f);
        CHECK(std::fabs(BearingTo(0.f, 0.f, 0.f, 1.f) - 1.5707963f) < 0.001f);
        // The wrap's drag from his spawn and the best disc: a few seconds to the edge, never past a cycle's quiet part.
        CHECK(DragSeconds(ZgHakkar::kSpawn.x, ZgHakkar::kSpawn.y) > 2.f);
        CHECK(DragSeconds(ZgHakkar::kBestDisc.x, ZgHakkar::kBestDisc.y) < 20.f);
        // The drag never ends at a stair head (the stairs are the way in, not a drop): from beside each, the drop is
        // past its 12 yd.
        for (ZgHakkar::Vec2 const& st : ZgHakkar::kStairHeads)
        {
            ZgHakkar::Vec2 const d = NearestDropPoint(st.x + 2.f, st.y);
            CHECK(std::hypot(d.x - st.x, d.y - st.y) >= ZgHakkar::Tune::kSonStairClearYd);
            CHECK(ZgHakkar::PolygonEdgeDistance(ZgHakkar::kDeckOutline, d.x, d.y) < 0.01f);    // on the outline
        }
        // The walk stops half a yard short of the drop, on the line to it.
        {
            ZgHakkar::Vec2 const drop = NearestDropPoint(ZgHakkar::kSpawn.x, ZgHakkar::kSpawn.y);
            ZgHakkar::Vec2 const end = DragEnd(ZgHakkar::kSpawn.x, ZgHakkar::kSpawn.y);
            CHECK(std::fabs(std::hypot(drop.x - end.x, drop.y - end.y) - 0.5f) < 0.01f);
            CHECK(ZgHakkar::OnDeck(end.x, end.y) || ZgHakkar::EdgeDistance(end.x, end.y) < 0.6f);
            ZgHakkar::Vec2 const here = DragEnd(drop.x, drop.y);
            CHECK(here.x == drop.x && here.y == drop.y);
        }
    }

    // ---- the Marks' pick ----
    {
        std::vector<MarkCandidate> c{ { 1, false, true, true }, { 2, false, false, true }, { 3, false, false, false },
            { 4, true, false, false }, { 5, false, false, false } };
        std::vector<std::uint64_t> const one = PickMarks(c, 1, NoRand);
        CHECK(one.size() == 1 && (one[0] == 3 || one[0] == 5));           // new players first
        std::vector<std::uint64_t> const three = PickMarks(c, 3, NoRand);
        CHECK(three.size() == 3);
        CHECK(std::find(three.begin(), three.end(), 2) != three.end());   // then the marked before
        CHECK(std::find(three.begin(), three.end(), 4) == three.end());   // a tank last
        std::vector<std::uint64_t> const five = PickMarks(c, 5, NoRand);
        CHECK(five.size() == 5 && five.back() == 4);
        CHECK(PickMarks(c, 9, NoRand).size() == c.size());
        CHECK(PickMarks({}, 3, NoRand).empty());
    }

    // ---- the reward ladder ----
    CHECK(PerTen(1) == 1 && PerTen(10) == 1 && PerTen(19) == 1 && PerTen(20) == 2 && PerTen(40) == 4);
    CHECK(PerTen(45) == 4);
    {
        Ladder const l0 = LadderFor(0, 20);
        CHECK(LadderRows(l0) == 0 && !l0.title);
        Ladder const l1 = LadderFor(1, 20);
        CHECK(l1.grabBags == 2 && l1.heroicItems == 0 && l1.hardModeItems == 0 && l1.mounts == 0);
        Ladder const l2 = LadderFor(2, 20);
        CHECK(l2.grabBags == 2 && l2.heroicItems == 2 && l2.hardModeItems == 0);
        // Ruling 12 at 20 players: 2 items; 4 items and 2 mounts; 6 items, 4 mounts and the title.
        Ladder const l3 = LadderFor(3, 20);
        CHECK(l3.hardModeItems == 2 && l3.mounts == 0 && !l3.title);
        Ladder const l4 = LadderFor(4, 20);
        CHECK(l4.hardModeItems == 4 && l4.mounts == 2 && !l4.title);
        Ladder const l5 = LadderFor(5, 20);
        CHECK(l5.hardModeItems == 6 && l5.mounts == 4 && l5.title);
        CHECK(l5.grabBags == 2 && l5.heroicItems == 2);
        // Df-23: the hard mode items are distinct, capped at the list's six; mounts repeat.
        Ladder const l40 = LadderFor(5, 40);
        CHECK(l40.hardModeItems == kHardModeListSize && l40.mounts == 8);
        CHECK(LadderFor(4, 40).hardModeItems == kHardModeListSize);
        CHECK(LadderRows(l40) == 30);           // over the corpse's 18: KT-R spills into a second chest
        Ladder const l10 = LadderFor(5, 10);
        CHECK(l10.hardModeItems == 3 && l10.mounts == 2 && l10.grabBags == 1);
        CHECK(LadderFor(9, 20).aspects == kLoaCount);
    }
    CHECK(kGrabBagGems.size() == 6 && kLadderMounts.size() == 2);

    return Report("zg_hakkar_hard_mode_test");
}
