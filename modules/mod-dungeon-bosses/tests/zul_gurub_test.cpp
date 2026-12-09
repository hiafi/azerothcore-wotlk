// Host tests for ZulGurubRework.h (WP-S0, the Zul'Gurub skeleton; HANDOFF section 5): the slots (the stock data ids
// 0-12 at their stock numbers, the hard mode kill slots), the encounter tables (DT-RH's OrderIndex pairing), the id
// slices and ranges tiling the `zul_gurub` reservation, the altar's verdicts and texts, the offerings through wipes,
// kills, cleaning and a reload, the pull latch, Hakkar's aspects and their override, the summon rules, the "ZR1" save
// with the stock "Z G" reader and the completed-encounter mask, the `.dbtest zg` knobs refused mid-fight and cleared
// at the fight's end (the kit's FightBook), the places, and the source wiring (every boss file registers under the
// stock instance name, wave 2 only behind kWave2Bound, the loader, the S0 rev's altar rows against kPriests).
#include "../src/ZulGurub/ZulGurubRework.h"
#include "../src/Kit/DungeonKitRaidLogic.h"
#include "check.h"
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>
#include <string>
#include <vector>

using namespace ZulGurubRework;
namespace S = DungeonKit::State;

namespace
{
    std::filesystem::path ModuleDir()
    {
        return std::filesystem::path(__FILE__).parent_path().parent_path();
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

    std::array<std::uint32_t, kBossCount> Fresh()
    {
        std::array<std::uint32_t, kBossCount> s{};
        s.fill(S::NotStarted);
        return s;
    }

    void Slots()
    {
        // The stock data ids (zulgurub.h) at their stock numbers: the stock scripts read them as boss states.
        CHECK(DATA_JEKLIK == 0 && DATA_VENOXIS == 1 && DATA_MARLI == 2 && DATA_ARLOKK == 3 && DATA_THEKAL == 4);
        CHECK(DATA_HAKKAR == 5 && DATA_MANDOKIR == 6 && DATA_JINDO == 7 && DATA_GAHZRANKA == 8);
        CHECK(DATA_EDGE_OF_MADNESS == 9 && DATA_LORKHAN == 10 && DATA_ZATH == 11 && DATA_OHGAN == 12);
        CHECK(kStockBossCount == 13 && kBossCount == 19 && kEncounterCount == 10);
        CHECK(kStockTypeEdgeOfMadness == kHardModeSlotBase);
        // Hard mode kill slots: the five priests and Hakkar, 13-18, and back.
        for (std::uint32_t slot = 0; slot < kBossCount; ++slot)
        {
            bool const hm = slot <= DATA_HAKKAR;
            CHECK(HasHardMode(slot) == hm);
            CHECK(IsPriestSlot(slot) == (slot <= DATA_THEKAL));
            if (hm)
            {
                CHECK(HardModeKillSlot(slot) == kHardModeSlotBase + slot);
                CHECK(HardModeBoss(HardModeKillSlot(slot)) == slot);
                CHECK(IsHardModeKillSlot(HardModeKillSlot(slot)));
            }
            else
                CHECK(HardModeKillSlot(slot) == kBossCount);
            CHECK(IsHardModeKillSlot(slot) == (slot >= 13));
        }
        CHECK(HardModeKillSlot(DATA_JEKLIK) == BOSS_JEKLIK_HARD_MODE);
        CHECK(HardModeKillSlot(DATA_VENOXIS) == BOSS_VENOXIS_HARD_MODE);
        CHECK(HardModeKillSlot(DATA_MARLI) == BOSS_MARLI_HARD_MODE);
        CHECK(HardModeKillSlot(DATA_ARLOKK) == BOSS_ARLOKK_HARD_MODE);
        CHECK(HardModeKillSlot(DATA_THEKAL) == BOSS_THEKAL_HARD_MODE);
        CHECK(HardModeKillSlot(DATA_HAKKAR) == BOSS_HAKKAR_HARD_MODE);
        CHECK(HardModeBoss(DATA_OHGAN) == kBossCount);

        // Keys: unique, by slot, the hard mode keys by kill slot.
        std::set<std::string> keys;
        for (std::uint32_t slot = 0; slot < kEncounterCount; ++slot)
        {
            keys.insert(kBossKeys[slot]);
            CHECK(SlotOfKey(kBossKeys[slot]) == slot);
        }
        for (char const* k : kHardModeKeys)
            keys.insert(k);
        for (char const* reserved : { "list", "state", "health", "count", "pull", "summon", "hardmode", "aspects",
            "lockout", "wave", "go", "boss" })
            CHECK(!keys.count(reserved));
        CHECK(keys.size() == kEncounterCount + kHardModeKeys.size());
        CHECK(SlotOfKey("gahz") == DATA_GAHZRANKA);
        CHECK(SlotOfKey("nope") == kEncounterCount);
        CHECK(std::string(kBossKeys[DATA_HAKKAR]) + "hm" == kHardModeKeys[BOSS_HAKKAR_HARD_MODE - kHardModeSlotBase]);
    }

    void Encounters()
    {
        // DT-RH's table (paired by OrderIndex): 1125 is Jeklik's copy of 785, 1126 Venoxis's of 784.
        CHECK(kEncounterNormal[DATA_JEKLIK] == 785 && kEncounterHeroic[DATA_JEKLIK] == 1125);
        CHECK(kEncounterNormal[DATA_VENOXIS] == 784 && kEncounterHeroic[DATA_VENOXIS] == 1126);
        CHECK(kEncounterNormal[DATA_MARLI] == 786 && kEncounterHeroic[DATA_MARLI] == 1127);
        CHECK(kEncounterNormal[DATA_MANDOKIR] == 787 && kEncounterHeroic[DATA_MANDOKIR] == 1128);
        CHECK(kEncounterNormal[DATA_EDGE_OF_MADNESS] == 788 && kEncounterHeroic[DATA_EDGE_OF_MADNESS] == 1129);
        CHECK(kEncounterNormal[DATA_THEKAL] == 789 && kEncounterHeroic[DATA_THEKAL] == 1130);
        CHECK(kEncounterNormal[DATA_GAHZRANKA] == 790 && kEncounterHeroic[DATA_GAHZRANKA] == 1131);
        CHECK(kEncounterNormal[DATA_ARLOKK] == 791 && kEncounterHeroic[DATA_ARLOKK] == 1132);
        CHECK(kEncounterNormal[DATA_JINDO] == 792 && kEncounterHeroic[DATA_JINDO] == 1133);
        CHECK(kEncounterNormal[DATA_HAKKAR] == 793 && kEncounterHeroic[DATA_HAKKAR] == 1134);
        // The bits are a permutation of 0-9 and follow the normal ids (784 bit 0 .. 793 bit 9).
        std::set<std::uint32_t> bits(kEncounterBit.begin(), kEncounterBit.end());
        CHECK(bits.size() == kEncounterCount && *bits.rbegin() == 9);
        for (std::uint32_t slot = 0; slot < kEncounterCount; ++slot)
        {
            CHECK(kEncounterBit[slot] == kEncounterNormal[slot] - 784);
            CHECK(SlotOfEncounterBit(kEncounterBit[slot]) == slot);
        }
        CHECK(SlotOfEncounterBit(10) == kEncounterCount);
        // Waves: the priests in 1, the rest in 2; both bound since W2-SETUP (2026-12-04), the gate stays to check
        // wave 1 alone.
        for (std::uint32_t slot = 0; slot < kEncounterCount; ++slot)
        {
            CHECK(kSlotWave[slot] == (IsPriestSlot(slot) ? 1u : 2u));
            CHECK(SlotBound(slot, false) == IsPriestSlot(slot));
            CHECK(SlotBound(slot, true));
        }
        CHECK(!SlotBound(DATA_LORKHAN, true));
        CHECK(kWave2Bound);
    }

    void Ids()
    {
        // The spell slices tile 215400-216399 in order with no gap.
        std::vector<IdRange> const spells{ kSpellsJeklik, kSpellsJeklikHardMode, kSpellsVenoxis,
            kSpellsVenoxisHardMode, kSpellsMarli, kSpellsMarliHardMode, kSpellsThekal, kSpellsThekalHardMode,
            kSpellsArlokk, kSpellsArlokkHardMode, kSpellsMandokir, kSpellsGahzranka, kSpellsEdge, kSpellsJindo,
            kSpellsHakkar, kSpellsHakkarHardMode, kSpellsFramework, kSpellsSpare };
        CHECK(spells.front().first == 215400 && spells.back().last == 216399);
        for (std::size_t i = 0; i < spells.size(); ++i)
        {
            CHECK(spells[i].first <= spells[i].last);
            if (i)
                CHECK(spells[i].first == spells[i - 1].last + 1);
        }
        CHECK(kSpellsFramework.Contains(SPELL_BLOOD_OFFERING));
        CHECK(kSpellsFramework.Contains(SPELL_INTOXICATING_VENOM));
        CHECK(kSpellsEdge.first == SPELL_EDGE_CREDIT);
        // The creature ranges tile 301400-301519.
        std::vector<IdRange> const creatures{ kCreaturesJeklik, kCreaturesVenoxis, kCreaturesMarli, kCreaturesThekal,
            kCreaturesArlokk, kCreaturesMandokir, kCreaturesGahzranka, kCreaturesEdge, kCreaturesJindo,
            kCreaturesHakkar, kCreaturesFramework };
        CHECK(creatures.front().first == 301400 && creatures.back().last == 301519);
        for (std::size_t i = 1; i < creatures.size(); ++i)
            CHECK(creatures[i].first == creatures[i - 1].last + 1);
        CHECK(kCreaturesFramework.first == 301510);
        // Gameobjects 301420-301469: the altars, the floor gong, the chest, the spares.
        std::uint32_t const gos[] = { GO_ALTAR_HIREEK, GO_ALTAR_HETHISS, GO_ALTAR_SHADRA, GO_ALTAR_SHIRVALLAH,
            GO_ALTAR_BETHEKK, GO_GONG_FLOOR, GO_HAKKAR_LADDER_CHEST };
        for (std::size_t i = 0; i < std::size(gos); ++i)
            CHECK(gos[i] == 301420 + i);
        CHECK(kGameObjectsSpare.first == 301427 && kGameObjectsSpare.last == 301469);
        CHECK(kGodslayerTitleId == 178);
        CHECK(SPELL_STOCK_HAKKAR_POWER == 24692 && SPELL_STOCK_HAKKAR_POWER_DOWN == 24693);
    }

    void Priests()
    {
        std::set<std::uint32_t> slots;
        for (std::uint32_t i = 0; i < kLoaCount; ++i)
        {
            Priest const& p = kPriests[i];
            CHECK(std::uint32_t(p.loa) == i);                   // drink order
            CHECK(IsPriestSlot(p.slot));
            CHECK(std::string(p.key) == kBossKeys[p.slot]);
            CHECK(p.altar == GO_ALTAR_HIREEK + i);
            CHECK(p.altarGuid == p.altar * 10);
            CHECK(PriestOfSlot(p.slot) == &p);
            CHECK(PriestOfAltar(p.altar) == &p);
            CHECK(LoaBit(p.loa) == (1u << i));
            slots.insert(p.slot);
        }
        CHECK(slots.size() == kLoaCount);
        CHECK(kPriests[LOA_HIREEK].slot == DATA_JEKLIK && kPriests[LOA_HETHISS].slot == DATA_VENOXIS);
        CHECK(kPriests[LOA_SHADRA].slot == DATA_MARLI && kPriests[LOA_SHIRVALLAH].slot == DATA_THEKAL);
        CHECK(kPriests[LOA_BETHEKK].slot == DATA_ARLOKK);
        CHECK(PriestOfSlot(DATA_HAKKAR) == nullptr && PriestOfAltar(GO_GONG_FLOOR) == nullptr);
        // NAVMESH "Altar spots" (section 3.8).
        CHECK(std::fabs(kPriests[LOA_HIREEK].altarSpot.x + 12183.2f) < 0.01f);
        CHECK(std::fabs(kPriests[LOA_BETHEKK].altarSpot.y + 1600.28f) < 0.01f);    // moved in game 2026-12-06
        // Data ids: offerings 20-24 and latches 30-35 stay clear of the stock ids and of each other.
        for (Priest const& p : kPriests)
        {
            CHECK(OfferingData(p.slot) >= 20 && OfferingData(p.slot) <= 24);
            CHECK(PullArmedData(p.slot) >= 30 && PullArmedData(p.slot) <= 34);
        }
        CHECK(PullArmedData(DATA_HAKKAR) == 35 && DATA_ASPECT_MASK == 40);
        // DC's test knobs (DC mirrors 94/95 in its ZulGurubData.h): past the GM ids 90-93, clear of every other id.
        CHECK(DATA_GM_LAST_REFUSAL == 93 && DATA_TEST_HEALTH == 94 && DATA_TEST_COUNT == 95);
    }

    void Altar()
    {
        // Order: bot, normal, dead, fighting, combat, already, accepted.
        CHECK(AltarCheck(true, true, false, S::NotStarted, false, true) == ALTAR_BOT);
        CHECK(AltarCheck(false, true, true, S::Done, false, true) == ALTAR_BOT);
        CHECK(AltarCheck(false, false, false, S::NotStarted, false, true) == ALTAR_NOT_HEROIC);
        CHECK(AltarCheck(false, false, false, S::NotStarted, false, false) == ALTAR_NOT_HEROIC);
        CHECK(AltarCheck(true, false, false, S::Done, false, true) == ALTAR_PRIEST_DEAD);
        CHECK(AltarCheck(true, false, true, S::InProgress, true, false) == ALTAR_PRIEST_FIGHTING);
        CHECK(AltarCheck(true, false, true, S::NotStarted, false, true) == ALTAR_IN_COMBAT);
        CHECK(AltarCheck(true, false, false, S::NotStarted, true, true) == ALTAR_ALREADY);
        CHECK(AltarCheck(true, false, false, S::NotStarted, false, false) == ALTAR_ALREADY);
        CHECK(AltarCheck(true, false, false, S::NotStarted, false, true) == ALTAR_ACCEPTED);
        CHECK(AltarCheck(true, false, false, S::Fail, true, false) == ALTAR_ACCEPTED);    // after a wipe: clean
        // The instance's own check.
        CHECK(OfferingChangeAllowed(true, S::NotStarted) && OfferingChangeAllowed(true, S::Fail));
        CHECK(!OfferingChangeAllowed(false, S::NotStarted));
        CHECK(!OfferingChangeAllowed(true, S::InProgress) && !OfferingChangeAllowed(true, S::Done));
        // A refusal has a line; a bot and an acceptance have none.
        for (std::uint32_t v = ALTAR_NOT_HEROIC; v <= ALTAR_NO_ALTAR; ++v)
            CHECK(std::string(AltarRefusalText(AltarVerdict(v))).size() > 10);
        CHECK(std::string(AltarRefusalText(ALTAR_BOT)).empty());
        CHECK(std::string(AltarRefusalText(ALTAR_ACCEPTED)).empty());
        CHECK(std::string(AltarRefusalText(ALTAR_NOT_HEROIC)) == "The loa does not answer.");
        // Texts.
        Priest const& shadra = kPriests[LOA_SHADRA];
        CHECK(AltarTextFor(shadra, false, S::NotStarted, false) == kAltarTextNoAnswer);
        CHECK(AltarTextFor(shadra, true, S::Done, false) == kAltarTextSilent);
        CHECK(AltarTextFor(shadra, true, S::NotStarted, true) == kAltarTextArmed);
        CHECK(AltarTextFor(shadra, true, S::NotStarted, false) == kAltarTextFirst + 2);
        CHECK(kAltarTextFirst + kLoaCount == kAltarTextNoAnswer && kAltarTextSilent == 900047);
        CHECK(kOfferingDamage == 500);
    }

    // A small model of the instance's offering and latch rules (instance_zulgurub_rework.cpp SetOffering /
    // OnSlotChanged) over the pure helpers: an offering holds through wipes, ends with its priest, and the kill slot
    // follows the pull's latch.
    struct Run
    {
        std::array<std::uint32_t, kBossCount> states = Fresh();
        std::uint32_t offerings = 0;
        std::array<bool, DATA_HAKKAR + 1> latch{};
        bool heroic = true;
        std::optional<std::uint32_t> aspectOverride;

        bool Offering(std::uint32_t slot) const
        {
            Priest const* p = PriestOfSlot(slot);
            return p && (offerings & LoaBit(p->loa));
        }

        bool SetOffering(std::uint32_t slot, bool arm)
        {
            Priest const* p = PriestOfSlot(slot);
            if (!p || !OfferingChangeAllowed(heroic, states[slot]))
                return false;
            offerings = arm ? (offerings | LoaBit(p->loa)) : (offerings & ~LoaBit(p->loa));
            return true;
        }

        std::uint32_t Aspects() const
        {
            return AspectMaskInForce(EarnedAspectMask(states), aspectOverride);
        }

        void Set(std::uint32_t slot, std::uint32_t state)
        {
            std::uint32_t const before = states[slot];
            states[slot] = state;
            if (HasHardMode(slot))
            {
                if (state == S::InProgress)
                    latch[slot] = PullArmed(slot, heroic, Offering(slot), Aspects());
                else if (state == S::Done)
                {
                    if (latch[slot])
                        states[HardModeKillSlot(slot)] = S::Done;
                    latch[slot] = false;
                }
                else if (AttemptEnded(before, state))
                    latch[slot] = false;
            }
            if (state == S::Done && IsPriestSlot(slot))
                if (Priest const* p = PriestOfSlot(slot))
                    offerings &= ~LoaBit(p->loa);
        }
    };

    void Offerings()
    {
        Run run;
        CHECK(run.SetOffering(DATA_JEKLIK, true) && run.Offering(DATA_JEKLIK));
        // A wipe: the latch was armed and ends; the offering holds.
        run.Set(DATA_JEKLIK, S::InProgress);
        CHECK(run.latch[DATA_JEKLIK]);
        CHECK(!run.SetOffering(DATA_JEKLIK, false));            // refused mid-fight
        run.Set(DATA_JEKLIK, S::NotStarted);
        CHECK(!run.latch[DATA_JEKLIK] && run.Offering(DATA_JEKLIK));
        // Cleaned, then pulled: no hard mode.
        CHECK(run.SetOffering(DATA_JEKLIK, false) && !run.Offering(DATA_JEKLIK));
        run.Set(DATA_JEKLIK, S::InProgress);
        CHECK(!run.latch[DATA_JEKLIK]);
        run.Set(DATA_JEKLIK, S::Done);
        CHECK(run.states[BOSS_JEKLIK_HARD_MODE] == S::NotStarted);
        CHECK(!run.SetOffering(DATA_JEKLIK, true));             // the priest is dead: silent
        // Venoxis on hard mode: the kill slot and the aspect; the offering ends with him.
        CHECK(run.SetOffering(DATA_VENOXIS, true));
        run.Set(DATA_VENOXIS, S::InProgress);
        run.Set(DATA_VENOXIS, S::Done);
        CHECK(run.states[BOSS_VENOXIS_HARD_MODE] == S::Done && !run.Offering(DATA_VENOXIS));
        CHECK(run.Aspects() == LoaBit(LOA_HETHISS) && AspectCount(run.Aspects()) == 1);
        // Normal: no offering, no latch even if one were armed by a stale save.
        Run normal;
        normal.heroic = false;
        CHECK(!normal.SetOffering(DATA_MARLI, true));
        normal.offerings = LoaBit(LOA_SHADRA);
        normal.Set(DATA_MARLI, S::InProgress);
        CHECK(!normal.latch[DATA_MARLI]);
        // Hakkar: a heroic pull with an aspect is armed; with none it is the plain heroic; the override wins.
        run.Set(DATA_HAKKAR, S::InProgress);
        CHECK(run.latch[DATA_HAKKAR]);
        run.Set(DATA_HAKKAR, S::Done);
        CHECK(run.states[BOSS_HAKKAR_HARD_MODE] == S::Done);
        Run none;
        none.Set(DATA_HAKKAR, S::InProgress);
        CHECK(!none.latch[DATA_HAKKAR]);
        none.Set(DATA_HAKKAR, S::Fail);
        none.aspectOverride = FirstAspects(5);
        none.Set(DATA_HAKKAR, S::InProgress);
        CHECK(none.latch[DATA_HAKKAR]);
        // The other bosses never latch.
        CHECK(!PullArmed(DATA_MANDOKIR, true, true, kAspectMaskAll));
        CHECK(!PullArmed(DATA_EDGE_OF_MADNESS, true, true, kAspectMaskAll));
    }

    void Aspects()
    {
        auto states = Fresh();
        CHECK(EarnedAspectMask(states) == 0);
        states[BOSS_THEKAL_HARD_MODE] = S::Done;
        states[BOSS_JEKLIK_HARD_MODE] = S::Done;
        CHECK(EarnedAspectMask(states) == (LoaBit(LOA_HIREEK) | LoaBit(LOA_SHIRVALLAH)));
        states[BOSS_HAKKAR_HARD_MODE] = S::Done;                    // not an aspect
        CHECK(AspectCount(EarnedAspectMask(states)) == 2);
        for (std::uint32_t n = 0; n <= 5; ++n)
            CHECK(AspectCount(FirstAspects(n)) == n);
        CHECK(FirstAspects(9) == kAspectMaskAll && FirstAspects(1) == LoaBit(LOA_HIREEK));
        CHECK(AspectMaskInForce(0x3, std::nullopt) == 0x3);
        CHECK(AspectMaskInForce(0x3, 0u) == 0);
        CHECK(AspectMaskInForce(0x3, 0xFFu) == kAspectMaskAll);
        CHECK(kAspectMaskAll == 0x1F && kAspectsClear > kLoaCount);
    }

    void Summons()
    {
        CHECK(SummonCheck(kSummonEdge, S::NotStarted, false) == SUMMON_DONE_NOW);
        CHECK(SummonCheck(kSummonGahzranka, S::Fail, false) == SUMMON_DONE_NOW);
        CHECK(SummonCheck(kSummonEdge, S::Done, false) == SUMMON_SLOT_DONE);
        CHECK(SummonCheck(kSummonGahzranka, S::InProgress, true) == SUMMON_SLOT_FIGHTING);
        CHECK(SummonCheck(kSummonEdge, S::NotStarted, true) == SUMMON_STANDS);
        CHECK(SummonCheck(3, S::NotStarted, false) == SUMMON_UNKNOWN);
        CHECK(SummonRestoreDue(true, S::NotStarted, false));
        CHECK(!SummonRestoreDue(true, S::Done, false));
        CHECK(!SummonRestoreDue(true, S::NotStarted, true));
        CHECK(!SummonRestoreDue(false, S::NotStarted, false));
        CHECK(IsEdgeEntry(NPC_GRILEK) && IsEdgeEntry(NPC_WUSHOOLAY) && !IsEdgeEntry(NPC_GAHZRANKA));
        CHECK(IsEdgeEntry(kEdgeSummonEntry));
        CHECK(StockGahzrankaData(true, S::NotStarted) == 1 && StockGahzrankaData(false, S::Done) == 1);
        CHECK(StockGahzrankaData(false, S::NotStarted) == 0);
    }

    void Save()
    {
        // Round trip.
        ZgSave save;
        save.states = Fresh();
        save.states[DATA_JEKLIK] = S::Done;
        save.states[BOSS_JEKLIK_HARD_MODE] = S::Done;
        save.states[DATA_MANDOKIR] = S::Done;
        save.offerings = LoaBit(LOA_SHADRA) | LoaBit(LOA_BETHEKK);
        save.hakkarLadder = 3;
        save.edgeSummoned = NPC_GRILEK;
        save.gahzSummoned = 1;
        std::string const text = FormatZgSave(save);
        CHECK(text.rfind("Z R 1 ", 0) == 0);
        ZgSave back;
        CHECK(ParseZgSave(text, back));
        CHECK(back.states == save.states && back.offerings == save.offerings && back.hakkarLadder == 3);
        CHECK(back.edgeSummoned == NPC_GRILEK && back.gahzSummoned == 1);
        // IN_PROGRESS loads NOT_STARTED; an offering of a dead priest, a kill slot without its boss and bad values go.
        ZgSave dirty = save;
        dirty.states[DATA_VENOXIS] = S::InProgress;
        dirty.states[BOSS_MARLI_HARD_MODE] = S::Done;           // Mar'li is not DONE
        dirty.offerings = kAspectMaskAll | 0x40;                // Hir'eek's priest is dead
        dirty.hakkarLadder = 9;
        dirty.edgeSummoned = 12345;
        dirty.gahzSummoned = 7;
        ZgSave clean;
        CHECK(ParseZgSave(FormatZgSave(dirty), clean));
        CHECK(clean.states[DATA_VENOXIS] == S::NotStarted && clean.states[BOSS_MARLI_HARD_MODE] == S::NotStarted);
        CHECK(clean.offerings == (kAspectMaskAll & ~LoaBit(LOA_HIREEK)));
        CHECK(clean.hakkarLadder == kLoaCount && clean.edgeSummoned == 0 && clean.gahzSummoned == 1);
        // A short tail (an older build of this save) leaves the rest at 0.
        ZgSave shortTail;
        CHECK(ParseZgSave("Z R 1 3 0 0", shortTail));
        CHECK(shortTail.states[DATA_JEKLIK] == S::Done && shortTail.offerings == 0);

        // The stock "Z G" save: 13 states into slots 0-12; IN_PROGRESS and SPECIAL load NOT_STARTED; no extras.
        ZgSave stock;
        CHECK(ParseZgSave("Z G 3 0 3 0 0 0 4 0 0 3 0 0 3", stock));
        CHECK(stock.states[DATA_JEKLIK] == S::Done && stock.states[DATA_MARLI] == S::Done);
        CHECK(stock.states[DATA_MANDOKIR] == S::NotStarted);   // SPECIAL (the Speaker) does not survive
        CHECK(stock.states[DATA_EDGE_OF_MADNESS] == S::Done && stock.states[DATA_OHGAN] == S::Done);
        CHECK(stock.states[BOSS_JEKLIK_HARD_MODE] == S::NotStarted && stock.offerings == 0);
        // The completed-encounter mask fills the slots by bit: bit 0 Venoxis (784), bit 9 Hakkar (793).
        ZgSave masked;
        CHECK(ParseZgSave("Z G 0 0 0 0 0 0 0 0 0 0 0 0 0", masked, (1u << 0) | (1u << 9)));
        CHECK(masked.states[DATA_VENOXIS] == S::Done && masked.states[DATA_HAKKAR] == S::Done);
        CHECK(masked.states[DATA_JEKLIK] == S::NotStarted);
        // The own save carries its own states: the mask is not applied.
        ZgSave own;
        CHECK(ParseZgSave(FormatZgSave(ZgSave{}), own, 1u << 0));
        CHECK(own.states[DATA_VENOXIS] == S::NotStarted);
        // Neither header is a prefix of the other; garbage is refused.
        ZgSave junk;
        CHECK(!ParseZgSave("S M", junk));
        CHECK(!ParseZgSave("Z", junk));
        CHECK(!ParseZgSave("", junk));
        CHECK(std::string(kSaveHeader).rfind(kStockSaveHeader, 0) != 0);
        CHECK(std::string(kStockSaveHeader).rfind(kSaveHeader, 0) != 0);
    }

    // The `.dbtest zg health|count` knobs (KT-R's FightBook, through RaidTest): refused while a fight runs in the
    // instance, taken by the next pull, gone at the fight's end.
    void Knobs()
    {
        using namespace DungeonKit::Raid;
        FightBook book;
        Key const inst = 309ull << 32 | 7;
        CHECK(book.ArmHealth(inst, 25, 1000) == ArmResult::Armed);
        CHECK(book.ArmCount(inst, 20, 1000) == ArmResult::Armed);
        LiveFight fight;
        fight.boss = 42;
        fight.bossKey = kBossKeys[DATA_JEKLIK];
        book.Open(inst, fight);
        CHECK(book.ArmHealth(inst, 50, 2000) == ArmResult::FightOpen);
        CHECK(book.ArmCount(inst, 10, 2000) == ArmResult::FightOpen);
        TestKnobs const taken = book.Take(inst, 2000);
        CHECK(taken.healthPct == 25 && taken.count == 20);
        CHECK(book.Close(inst, 42) && !book.AnyOpen(inst));
        TestKnobs const after = book.Take(inst, 3000);
        CHECK(after.healthPct == 100 && after.count == 0);
        CHECK(book.ArmHealth(inst, 0, 3000) == ArmResult::Invalid);
        CHECK(book.ArmHealth(inst, 100, 3000) == ArmResult::Cleared);
    }

    void Places()
    {
        std::set<std::string> names;
        for (Place const& p : kPlaces)
        {
            CHECK(names.insert(p.name).second);
            CHECK(p.at.x < -11400.f && p.at.x > -12400.f && p.at.y < -1200.f && p.at.y > -2100.f);
        }
        for (char const* key : kBossKeys)
            CHECK(names.count(key) == 1);
        CHECK(names.count("entrance") == 1);
        for (Priest const& p : kPriests)
            CHECK(names.count(std::string("altar-") + (p.loa == LOA_HIREEK ? "hireek" : p.loa == LOA_HETHISS ? "hethiss"
                : p.loa == LOA_SHADRA ? "shadra" : p.loa == LOA_SHIRVALLAH ? "shirvallah" : "bethekk")) == 1);
    }

    void Sources()
    {
        std::filesystem::path const src = ModuleDir() / "src" / "ZulGurub";
        std::string const loader = ReadFile(ModuleDir() / "src" / "dungeon_bosses_loader.cpp");
        std::size_t bossFiles = 0;
        for (auto const& entry : std::filesystem::directory_iterator(src))
        {
            if (entry.path().extension() != ".cpp")
                continue;
            std::string const text = ReadFile(entry.path());
            std::string const name = entry.path().filename().string();
            // Every AddSC_ of the folder is declared and called by the loader.
            for (std::size_t at = text.find("\nvoid AddSC_"); at != std::string::npos;
                at = text.find("\nvoid AddSC_", at + 1))
            {
                std::string const fn = text.substr(at + 6, text.find('(', at) - at - 6);
                CHECK(Has(loader, "void " + fn + "();"));
                CHECK(Has(loader, "    " + fn + "();"));
            }
            if (name.rfind("boss_", 0) != 0)
                continue;
            ++bossFiles;
            CHECK(Has(text, "ZulGurubRework::kInstanceScriptName"));
            CHECK(Has(text, ": public DungeonKit::RaidBossAI"));
            bool const wave2 = Has(text, "if (kWave2Bound)\n        RegisterDungeonReworkCreatureAI(");
            bool const priest = name == "boss_jeklik_rework.cpp" || name == "boss_venoxis_rework.cpp"
                || name == "boss_marli_rework.cpp" || name == "boss_thekal_rework.cpp"
                || name == "boss_arlokk_rework.cpp";
            CHECK(wave2 == !priest);
        }
        CHECK(bossFiles == kEncounterCount);
        std::string const instance = ReadFile(src / "instance_zulgurub_rework.cpp");
        CHECK(Has(instance, "InstanceMapScript(kInstanceScriptName, kMapZulGurub)"));
        CHECK(Has(instance, "SetBossNumber(kBossCount)") && Has(instance, "SetHeaders(kSaveHeader)"));
        CHECK(!Has(instance, "SPELL_STOCK_HAKKAR_POWER_DOWN, true"));    // ruling 9: never cast
        // The shell is called after the boss files (later dungeons' shells may follow it, Stormwind Stockade S0).
        CHECK(Has(loader, "    AddSC_dungeon_bosses_zg_commandscript();\n"));
        CHECK(loader.find("    AddSC_dungeon_bosses_zg_commandscript();")
            > loader.find("    AddSC_instance_zulgurub_rework();"));
        std::string const shell = ReadFile(ModuleDir() / "src" / "Kit" / "DungeonTestCommand.cpp");
        // At least the 16 Zul'Gurub raised it to (Wailing Caverns KT-WC raised it to 24).
        std::size_t const capAt = shell.find("kMaxShells = ");
        CHECK(capAt != std::string::npos && std::stoul(shell.substr(capAt + 13)) >= 16);

        // The S0 rev: every altar row matches kPriests (guid, entry, map 309, spawnMask 5, the spot).
        std::filesystem::path const sqlDir = ModuleDir().parent_path().parent_path() / "data" / "sql" / "updates"
            / "pending_db_world";
        std::string rev;
        if (std::filesystem::exists(sqlDir))
            for (auto const& entry : std::filesystem::directory_iterator(sqlDir))
            {
                std::string const text = ReadFile(entry.path());
                if (Has(text, "Zul'Gurub build WP-S0, the skeleton"))
                    rev = text;
            }
        CHECK(!rev.empty());
        std::string const moves = std::filesystem::exists(sqlDir / "rev_altar_moves_zul_gurub.sql")
            ? ReadFile(sqlDir / "rev_altar_moves_zul_gurub.sql") : std::string();
        CHECK(!moves.empty());
        for (Priest const& p : kPriests)
        {
            std::ostringstream row;
            row.setf(std::ios::fixed);
            row.precision(1);
            row << "(" << p.altarGuid << ", " << p.altar << ", 309, 0, 0, 5, 1, " << p.altarSpot.x << ", "
                << p.altarSpot.y << ", " << p.altarSpot.z << ", ";
            // Three altars moved in game (2026-12-06): rev_altar_moves_zul_gurub.sql's UPDATE holds their spot.
            std::ostringstream moved;
            moved.setf(std::ios::fixed);
            moved.precision(2);
            moved << "`position_x` = " << p.altarSpot.x << ", `position_y` = " << p.altarSpot.y << ", `position_z` = "
                << p.altarSpot.z << "\n    WHERE `id` = " << p.altar << " AND `guid` = " << p.altarGuid << ";";
            CHECK(Has(rev, row.str()) || Has(moves, moved.str()));
            CHECK(Has(rev, "(" + std::to_string(p.altar) + ", 2, "));
        }
        CHECK(Has(rev, std::to_string(kAltarGossipMenu) + ", 0, 0, 'Offer your blood.'"));
        CHECK(Has(rev, std::to_string(kAltarGossipMenu) + ", 1, 0, 'Clean the altar.'"));
        CHECK(Has(rev, "(0, 24692, 2, ") && Has(rev, "(0, 24693, 2, "));
        CHECK(Has(rev, "DELETE FROM `game_event_gameobject` WHERE `guid` = 28704"));
        CHECK(!Has(rev, "SET `flags_extra`") && !Has(rev, "`flags_extra` ="));
        // R-INST M1: every DB boss respawns on the weekly lockout, and the instance registers the same spawns.
        for (BossSpawn const& spawn : kBossSpawns)
            CHECK(Has(rev, "SET `spawntimesecs` = 604800 WHERE `guid` = " + std::to_string(spawn.guid)
                + " AND `id` = "));
        CHECK(Has(instance, "RegisterBossSpawn(spawn.guid, spawn.slot)"));
        CHECK(Has(instance, "SlotWriteAllowed(id, before, uint32(state), _gmSlotWrite)"));
    }

    // R-INST M1, m2: a DONE kill sticks against everything but the GM; the bookkeeping slots move freely.
    void KillSticksGuard()
    {
        namespace S = DungeonKit::State;
        for (uint32_t slot = 0; slot < kBossCount; ++slot)
        {
            bool const sticks = slot < kEncounterCount || slot >= kHardModeSlotBase;
            CHECK(KillSticks(slot) == sticks);
            for (uint32_t to : { S::NotStarted, S::InProgress, S::Fail, S::Special })
            {
                CHECK(SlotWriteAllowed(slot, S::Done, to, false) == !sticks);
                CHECK(SlotWriteAllowed(slot, S::Done, to, true));               // `.dbtest zg boss`
                CHECK(SlotWriteAllowed(slot, S::NotStarted, to, false));
                CHECK(SlotWriteAllowed(slot, S::InProgress, to, false));
            }
            CHECK(SlotWriteAllowed(slot, S::InProgress, S::Done, false));
            CHECK(SlotWriteAllowed(slot, S::Done, S::Done, false));
        }
        // The two findings: a respawned boss's Reset and the Speaker's SPECIAL on a dead Mandokir.
        CHECK(!SlotWriteAllowed(DATA_HAKKAR, S::Done, S::NotStarted, false));
        CHECK(!SlotWriteAllowed(DATA_MANDOKIR, S::Done, S::Special, false));
        CHECK(!SlotWriteAllowed(BOSS_HAKKAR_HARD_MODE, S::Done, S::NotStarted, false));
        CHECK(SlotWriteAllowed(DATA_OHGAN, S::Done, S::NotStarted, false));   // Mandokir's Reset revives Ohgan
        // The spawns: seven distinct guids on seven distinct DB bosses; the summoned encounters have none.
        std::set<uint32_t> guids;
        std::set<uint32_t> slots;
        for (BossSpawn const& spawn : kBossSpawns)
        {
            guids.insert(spawn.guid);
            slots.insert(spawn.slot);
            CHECK(IsEncounterSlot(spawn.slot));
        }
        CHECK(guids.size() == kBossSpawns.size() && slots.size() == kBossSpawns.size());
        CHECK(!slots.count(DATA_ARLOKK) && !slots.count(DATA_GAHZRANKA) && !slots.count(DATA_EDGE_OF_MADNESS));
    }
}

int main()
{
    Slots();
    Encounters();
    Ids();
    Priests();
    Altar();
    Offerings();
    Aspects();
    Summons();
    Save();
    Knobs();
    Places();
    Sources();
    KillSticksGuard();
    return Report("zul_gurub_test");
}
