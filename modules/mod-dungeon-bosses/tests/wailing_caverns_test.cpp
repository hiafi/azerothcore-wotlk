// Host tests for WailingCavernsRework.h (WP-S0, the Wailing Caverns skeleton; handoff section 3.2 item 12): slots,
// sections, data ids and the id slices; every slot x reload; the stock five-number save; the awakening in every
// four-lord order x reload; the Fragments' count, carried health and lost bits x reload; the hard mode flag, verdict
// and loot bit x reload; the rare's roll persistence; the ledge boxes; the rooms against the spawns; the dream plans;
// the normal health; sections apart (rule 76); every listed boss file's NoAssist call (rule 29) and the instance's
// source and loader lines.
#include "../src/WailingCaverns/WailingCavernsRework.h"
#include "check.h"
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <numeric>
#include <set>
#include <sstream>
#include <string>

using namespace WailingCavernsRework;
namespace S = DungeonKit::State;
namespace R = DungeonKit::Roll;

namespace
{
    std::string ReadFile(std::filesystem::path const& path)
    {
        std::ifstream in(path);
        std::stringstream text;
        text << in.rdbuf();
        return text.str();
    }

    std::filesystem::path SourceDir()
    {
        return std::filesystem::path(__FILE__).parent_path().parent_path() / "src" / "WailingCaverns";
    }

    std::size_t Count(std::string const& text, std::string const& what)
    {
        std::size_t n = 0;
        for (std::size_t at = text.find(what); at != std::string::npos; at = text.find(what, at + what.size()))
            ++n;
        return n;
    }

    WcSave Reloaded(WcSave const& s, bool heroic)
    {
        WcSave out;
        CHECK(ParseWcSave(FormatWcSave(s), out, heroic));
        return out;
    }

    bool SameSave(WcSave const& a, WcSave const& b)
    {
        return a.states == b.states && a.awakening == b.awakening && a.fragments.killed == b.fragments.killed
            && a.fragments.lost == b.fragments.lost && a.fragments.damage == b.fragments.damage
            && a.hardMode == b.hardMode && a.rareRoll == b.rareRoll && a.dreamLook == b.dreamLook;
    }

    void TestSlotsAndIds()
    {
        CHECK(kBossCount == 10 && kEncounterBossCount == 8 && kMapWailingCaverns == 43);
        CHECK(std::string(kInstanceScriptName) == "instance_wailing_caverns");
        CHECK(std::string(kSaveHeader) == "WCR");
        std::set<std::uint32_t> normal(kEncounterNormal.begin(), kEncounterNormal.end());
        std::set<std::uint32_t> heroic(kEncounterHeroic.begin(), kEncounterHeroic.end());
        CHECK(normal.size() == kEncounterBossCount && heroic.size() == kEncounterBossCount);
        for (std::uint32_t slot = 0; slot < kEncounterBossCount; ++slot)
        {
            CHECK(kEncounterNormal[slot] == 585 + slot);
            CHECK(kEncounterHeroic[slot] == 1156 + slot);
        }
        // sections: north 0-2, south 3-6 and 8, full 7 and 9
        for (std::uint32_t slot : { 0u, 1u, 2u })
            CHECK(SectionOf(slot) == SECTION_NORTH);
        for (std::uint32_t slot : { 3u, 4u, 5u, 6u, 8u })
            CHECK(SectionOf(slot) == SECTION_SOUTH);
        for (std::uint32_t slot : { 7u, 9u })
            CHECK(SectionOf(slot) == SECTION_FULL);
        CHECK(SectionOf(kBossCount) == SECTION_NONE);
        CHECK(SectionByNumber(SECTION_NORTH)->endSlot == BOSS_COBRAHN
            && SectionByNumber(SECTION_NORTH)->lfgNormal == 1);
        CHECK(SectionByNumber(SECTION_SOUTH)->endSlot == BOSS_VERDAN
            && SectionByNumber(SECTION_SOUTH)->lfgNormal == 332);
        CHECK(SectionByNumber(SECTION_NORTH)->lfgHeroic == 333 && SectionByNumber(SECTION_SOUTH)->lfgHeroic == 334);
        CHECK(!SectionByNumber(SECTION_FULL) && !SectionByNumber(0));
        for (FinderSection const& s : kFinderSections)
            CHECK(SectionOf(s.endSlot) == s.number);
        // the lords: slots, both sections, LordOfSlot round trip
        std::set<std::uint32_t> lordSections;
        for (std::uint32_t lord = 0; lord < kLordCount; ++lord)
        {
            CHECK(LordOfSlot(kLordSlot[lord]) == lord);
            lordSections.insert(SectionOf(kLordSlot[lord]));
        }
        CHECK(lordSections.size() == 2);
        for (std::uint32_t slot : { BOSS_KRESH, BOSS_SKUM, BOSS_VERDAN, BOSS_MUTANUS, BOSS_FAERIE_DRAGON,
            BOSS_WAKE_ALL })
            CHECK(!LordOfSlot(slot));
        // the stock aliases: 3 when the slot is DONE (the GetData(4) bug fixed), 0 otherwise; nothing past 4
        CHECK(kStockDataSlot[0] == BOSS_COBRAHN && kStockDataSlot[1] == BOSS_PYTHAS
            && kStockDataSlot[2] == BOSS_ANACONDRA && kStockDataSlot[3] == BOSS_SERPENTIS
            && kStockDataSlot[4] == BOSS_MUTANUS);
        for (std::uint32_t type = 0; type < 5; ++type)
        {
            CHECK(StockDataAnswer(type, S::Done) == S::Done);
            CHECK(StockDataAnswer(type, S::NotStarted) == S::NotStarted);
            CHECK(StockDataAnswer(type, S::InProgress) == S::NotStarted);
        }
        CHECK(!StockDataAnswer(5, S::Done) && !StockDataAnswer(DATA_AWAKENING, S::Done));
        // the new data ids start at 100, the GM's at 190, none collides with a stock alias
        std::set<std::uint32_t> ids{ DATA_AWAKENING, DATA_FANG_LORDS_DONE, DATA_FRAGMENT_COUNT, DATA_FRAGMENT_KILLED,
            DATA_FRAGMENT_LOST, DATA_FRAGMENT_HEALTH_BASE, DATA_FRAGMENT_HEALTH_BASE + 1, DATA_FRAGMENT_HEALTH_BASE + 2,
            DATA_FRAGMENT_HEALTH_BASE + 3, DATA_HARD_MODE, DATA_HARD_MODE_ARM, DATA_HARD_MODE_OFFERED,
            DATA_HARD_MODE_VERDICT, DATA_HARD_MODE_KILLED, DATA_HARD_MODE_STAND_DOWN, DATA_RARE_ROLL, DATA_DREAM_LOOK,
            DATA_GM_SLOT, DATA_GM_FRAGMENTS, DATA_GM_HARD_MODE, DATA_GM_AWAKENING, DATA_GM_RARE, DATA_GM_RESET,
            DATA_GM_DREAM_LOOK };
        CHECK(ids.size() == 24 && *ids.begin() >= 100 && *ids.rbegin() < kGuidBossBase);
        // the boss files and script names
        std::set<std::string> files(kBossFiles.begin(), kBossFiles.end());
        CHECK(files.size() == kBossFiles.size());
        std::set<std::string> scripts(kBossScriptNames.begin(), kBossScriptNames.end());
        CHECK(scripts.size() == kBossScriptNames.size());
        for (char const* script : kBossScriptNames)
            CHECK(files.count(std::string(script) + ".cpp") == 1);
        std::set<std::string> keys(kBossKeys.begin(), kBossKeys.end());
        CHECK(keys.size() == kBossCount);
        for (char const* reserved : { "list", "state", "section", "dream", "fragments", "awaken", "hardmode", "ledge",
            "spawn", "go", "where", "boss", "reset" })
            CHECK(keys.count(reserved) == 0);
    }

    void TestSlices()
    {
        // the spell slices tile the reservation without overlap, in order
        std::uint32_t next = kSpellsReservation.first;
        for (IdSlice const& s : kSpellSlices)
        {
            CHECK(s.first == next && s.last >= s.first);
            next = s.last + 1;
        }
        CHECK(next == kSpellsReservation.last + 1);
        CHECK(kSpellsShared.first == 219400 && kSpellsShared.last == 219439 && kSpellsKit.first == 219440);
        for (std::uint32_t id : { kSpellWeakenedCopy, SPELL_NIGHTMARE_FRAGMENT, SPELL_DISCIPLE_OWL_FORM,
            SPELL_DISCIPLE_AWAKENING, SPELL_LEDGE_SLOW_FALL })
            CHECK(kSpellsShared.Contains(id));
        for (std::uint32_t id : { NPC_DREAM_PORTAL_ANCHOR, NPC_DREAM_STALKER, NPC_BOTH_WORLDS_STALKER,
            NPC_LEDGE_STALKER, NPC_FRAGMENT })
            CHECK(kCreaturesShared.Contains(id) && kCreaturesReservation.Contains(id));
        CHECK(kCreaturesReservation.Contains(NPC_TAMRA) && kCreaturesReservation.Contains(NPC_HALWEN));
        CHECK(!kCreaturesShared.Contains(NPC_TAMRA));
        CHECK(kGameObjectsShared.Contains(GO_DREAM_PORTAL) && kGameObjectsShared.Contains(GO_NIGHTMARE_PORTAL));
        CHECK(kGameObjectsReservation.Contains(kGameObjectsShared.last));
        CHECK(kGossipMenus.Contains(kGossipMenuWaiting) && kGossipMenus.Contains(kGossipMenuIdle)
            && kGossipMenus.Contains(kGossipMenuDone) && kGossipMenus.Size() == 3);
        CHECK(kNpcTexts.Contains(kNpcTextWaiting) && kNpcTexts.Contains(kNpcTextIdle)
            && kNpcTexts.Contains(kNpcTextDone));
        CHECK(kGossipOptionWake == 0 && kGossipOptionWakeAll == 1);
        CHECK(kPhaseBoth == 3 && (kPhaseAwake & kPhaseDream) == 0);
    }

    void TestEverySlotReload()
    {
        for (bool heroic : { false, true })
            for (std::uint32_t slot = 0; slot < kBossCount; ++slot)
                for (std::uint32_t state = S::NotStarted; state <= S::ToBeDecided; ++state)
                {
                    WcSave s;
                    s.states[slot] = state;
                    // slot 9 needs Mutanus DONE and the heroic flag to stay DONE
                    if (slot == BOSS_WAKE_ALL)
                    {
                        s.states[BOSS_MUTANUS] = S::Done;
                        s.hardMode = 1;
                    }
                    WcSave const r = Reloaded(s, heroic);
                    std::uint32_t const want = DungeonKit::SanitizeLoadedState(state);
                    if (slot == BOSS_WAKE_ALL)
                        CHECK(r.states[slot] == (heroic && want == S::Done ? S::Done : S::NotStarted));
                    else
                        CHECK(r.states[slot] == want);
                    for (std::uint32_t other = 0; other < kBossCount; ++other)
                        if (other != slot && !(slot == BOSS_WAKE_ALL && other == BOSS_MUTANUS))
                            CHECK(r.states[other] == S::NotStarted);
                    CHECK(!r.legacy);
                }
        // a short tail (a save from an older build) loads its extras as 0
        WcSave out;
        CHECK(ParseWcSave("W C R 3 3 0 0 0 0 0 0 0 0", out, false));
        CHECK(out.states[0] == S::Done && out.states[1] == S::Done && out.rareRoll == R::Unrolled);
        CHECK(!ParseWcSave("", out, false) && !ParseWcSave("D M R 3", out, false));
    }

    void TestLegacySave()
    {
        WcSave out;
        // the live all-zero save (FS 1.1): a fresh run
        CHECK(ParseWcSave("0 0 0 0 0 ", out, false));
        CHECK(out.legacy && FangLordsDone(out.states) == 0 && out.awakening == AWAKE_IDLE);
        for (std::uint32_t s : out.states)
            CHECK(s == S::NotStarted);
        // value 3 maps to slots 1, 3, 0, 5, 7
        CHECK(ParseWcSave("3 0 0 0 0 ", out, false) && out.states[BOSS_COBRAHN] == S::Done);
        CHECK(ParseWcSave("0 3 0 0 0 ", out, false) && out.states[BOSS_PYTHAS] == S::Done);
        CHECK(ParseWcSave("0 0 3 0 0 ", out, false) && out.states[BOSS_ANACONDRA] == S::Done);
        CHECK(ParseWcSave("0 0 0 3 0 ", out, false) && out.states[BOSS_SERPENTIS] == S::Done);
        CHECK(ParseWcSave("0 0 0 0 3 ", out, false) && out.states[BOSS_MUTANUS] == S::Done);
        CHECK(ParseWcSave("3 3 3 3 0 ", out, true) && FangLordsDone(out.states) == 4
            && out.awakening == AWAKE_WAITING);
        // a stock save of a run whose Mutanus died: Done; the heroic Fragments of an old run are lost (lords DONE)
        CHECK(ParseWcSave("3 3 3 3 3 ", out, true) && out.awakening == AWAKE_DONE);
        CHECK(out.fragments.killed == 0 && out.fragments.lost == kLordMaskAll && out.fragments.Count() == 0);
        // other values than 3 mark nothing; the completed-encounter mask marks its slots (Kresh, Verdan, the rare not)
        CHECK(ParseWcSave("1 2 0 0 0 ", out, false) && FangLordsDone(out.states) == 0);
        CHECK(ParseWcSave("0 0 0 0 0 ", out, false, (1u << BOSS_KRESH) | (1u << BOSS_VERDAN)));
        CHECK(out.states[BOSS_KRESH] == S::Done && out.states[BOSS_VERDAN] == S::Done
            && out.states[BOSS_FAERIE_DRAGON] == S::NotStarted);
        // anything else is not a stock save
        CHECK(!ParseWcSave("0 0 0 0 ", out, false));
        CHECK(!ParseWcSave("0 0 0 0 0 0 ", out, false));
        CHECK(!ParseWcSave("W C 0 0 0 0 0", out, false));
        // this script's save is never read as a stock one
        WcSave s;
        s.states[BOSS_KRESH] = S::Done;
        CHECK(ParseWcSave(FormatWcSave(s), out, false) && !out.legacy && out.states[BOSS_KRESH] == S::Done);
    }

    void TestAwakeningEveryOrder()
    {
        std::array<std::uint32_t, kLordCount> order{ { 0, 1, 2, 3 } };
        std::size_t orders = 0;
        do
        {
            ++orders;
            for (bool heroic : { false, true })
            {
                WcSave s;
                std::uint32_t state = AWAKE_IDLE;
                for (std::size_t i = 0; i < kLordCount; ++i)
                {
                    s.states[kLordSlot[order[i]]] = S::Done;
                    std::uint32_t const lords = FangLordsDone(s.states);
                    CHECK(lords == i + 1);
                    bool const starts = FlightStarts(state, lords);
                    CHECK(starts == (i + 1 == kLordCount));
                    if (starts)
                        state = AWAKE_FLYING;
                    s.awakening = state;
                    WcSave const r = Reloaded(s, heroic);
                    // a reload mid-flight lands him at Waiting; before the fourth he stays Idle
                    CHECK(r.awakening == (i + 1 == kLordCount ? std::uint32_t(AWAKE_WAITING)
                        : std::uint32_t(AWAKE_IDLE)));
                    CHECK(r.states == s.states);
                }
                // Kresh, Skum, Verdan and the rare are never needed (ruling 7)
                CHECK(s.states[BOSS_KRESH] == S::NotStarted && s.states[BOSS_SKUM] == S::NotStarted
                    && s.states[BOSS_VERDAN] == S::NotStarted);
            }
        } while (std::next_permutation(order.begin(), order.end()));
        CHECK(orders == 24);

        // D9's writes
        for (std::uint32_t from = 0; from < kAwakeningStateCount; ++from)
            for (std::uint32_t to = 0; to < kAwakeningStateCount + 1; ++to)
            {
                bool const want = (from == AWAKE_WAITING && to == AWAKE_RITUAL)
                    || (from == AWAKE_RITUAL && (to == AWAKE_FIGHT || to == AWAKE_WAITING))
                    || (from == AWAKE_FIGHT && to == AWAKE_WAITING);
                CHECK(AwakeningSetAllowed(from, to) == want);
            }
        // the backstop at Mutanus's slot change
        CHECK(AwakeningOnMutanusState(AWAKE_FIGHT, S::NotStarted) == AWAKE_WAITING);
        CHECK(AwakeningOnMutanusState(AWAKE_FIGHT, S::Fail) == AWAKE_WAITING);
        CHECK(AwakeningOnMutanusState(AWAKE_RITUAL, S::NotStarted) == AWAKE_WAITING);
        CHECK(AwakeningOnMutanusState(AWAKE_FIGHT, S::InProgress) == AWAKE_FIGHT);
        CHECK(AwakeningOnMutanusState(AWAKE_WAITING, S::NotStarted) == AWAKE_WAITING);
        CHECK(AwakeningOnMutanusState(AWAKE_FIGHT, S::Done) == AWAKE_DONE);
        CHECK(AwakeningOnMutanusState(AWAKE_IDLE, S::NotStarted) == AWAKE_IDLE);
        // every saved state settles by the slots
        for (std::uint32_t saved = 0; saved < kAwakeningStateCount + 3; ++saved)
        {
            WcSave s;
            s.awakening = saved;
            CHECK(Reloaded(s, false).awakening == AWAKE_IDLE);
            for (std::uint32_t slot : kLordSlot)
                s.states[slot] = S::Done;
            CHECK(Reloaded(s, false).awakening == AWAKE_WAITING);
            s.states[BOSS_MUTANUS] = S::Done;
            CHECK(Reloaded(s, false).awakening == AWAKE_DONE);
        }
        // a GM-forced state is not overwritten by a lord's DONE
        CHECK(!FlightStarts(AWAKE_WAITING, 4) && !FlightStarts(AWAKE_DONE, 4) && !FlightStarts(AWAKE_IDLE, 3));
        // the Disciple's place and menu by state; Naralex after a restart
        CHECK(!DiscipleAtRitualSpot(AWAKE_IDLE) && !DiscipleAtRitualSpot(AWAKE_FLYING));
        for (std::uint32_t s : { AWAKE_WAITING, AWAKE_RITUAL, AWAKE_FIGHT, AWAKE_DONE })
            CHECK(DiscipleAtRitualSpot(s));
        CHECK(DiscipleMenu(AWAKE_IDLE) == kGossipMenuIdle && DiscipleMenu(AWAKE_FLYING) == kGossipMenuIdle);
        CHECK(DiscipleMenu(AWAKE_WAITING) == kGossipMenuWaiting && DiscipleMenu(AWAKE_FIGHT) == kGossipMenuWaiting);
        CHECK(DiscipleMenu(AWAKE_DONE) == kGossipMenuDone);
        CHECK(NaralexRestored(false, S::NotStarted) == NARALEX_ASLEEP && NaralexRestored(true, S::InProgress)
            == NARALEX_ASLEEP);
        CHECK(NaralexRestored(false, S::Done) == NARALEX_AWAKE && NaralexRestored(true, S::Done) == NARALEX_AWAKE);
        // the flight: the straight line fits the watchdog at Owl Form's run speed (7 yd/s + 150%)
        float const flight = std::hypot(kRitualSpot.x - kDiscipleSpawn.x, kRitualSpot.y - kDiscipleSpawn.y);
        CHECK(flight > 250.f && flight < 300.f);
        CHECK(kFlightSpeedYdS == 7.f * 2.5f && flight / kFlightSpeedYdS * 1000.f < float(kFlightWatchdogMs));
        // the ritual spot and Mutanus's stop are beside the bed, not the river spot 38 yd out
        CHECK(Dist2D(kRitualSpot.x, kRitualSpot.y, kNaralexBed) < 4.f);
        CHECK(Dist2D(kMutanusStop.x, kMutanusStop.y, kNaralexBed) < 4.f);
    }

    void TestFragments()
    {
        Fragments f;
        CHECK(f.Count() == 0 && f.Health(LORD_PYTHAS) == kFragmentHealth);
        // normal: nothing is due and every report is refused
        CHECK(!FragmentDue(false, f, LORD_PYTHAS, S::NotStarted));
        CHECK(ApplyFragmentReport(f, false, LORD_PYTHAS, S::NotStarted, 10) == FRAGMENT_REFUSED);
        CHECK(FragmentMarkerStacks(false, GmFragments(4)) == 0);
        // heroic: carried health only goes down; a wipe of its lord keeps it (s7 #30 a A)
        CHECK(FragmentDue(true, f, LORD_PYTHAS, S::InProgress));
        CHECK(ApplyFragmentReport(f, true, LORD_PYTHAS, S::InProgress, 21000) == FRAGMENT_CARRIED);
        CHECK(f.Health(LORD_PYTHAS) == 21000);
        CHECK(ApplyFragmentReport(f, true, LORD_PYTHAS, S::NotStarted, 25000) == FRAGMENT_CARRIED);
        CHECK(f.Health(LORD_PYTHAS) == 21000);
        CHECK(ApplyFragmentReport(f, true, LORD_PYTHAS, S::InProgress, 99999) == FRAGMENT_CARRIED);
        CHECK(f.Health(LORD_PYTHAS) == 21000);
        WcSave s;
        s.fragments = f;
        CHECK(Reloaded(s, true).fragments.Health(LORD_PYTHAS) == 21000);
        CHECK(Reloaded(s, false).fragments.Health(LORD_PYTHAS) == kFragmentHealth);  // no Fragments on normal
        // killed: one stack, never twice, never due again
        CHECK(ApplyFragmentReport(f, true, LORD_PYTHAS, S::InProgress, 0) == FRAGMENT_KILLED);
        CHECK(f.Count() == 1 && f.Health(LORD_PYTHAS) == 0 && !FragmentDue(true, f, LORD_PYTHAS, S::InProgress));
        CHECK(ApplyFragmentReport(f, true, LORD_PYTHAS, S::InProgress, 0) == FRAGMENT_REFUSED && f.Count() == 1);
        CHECK(!LoseFragmentAtLordDone(f, true, LORD_PYTHAS) && f.lost == 0);
        // a lord killed first loses his Fragment for the run; a report after his DONE is refused
        CHECK(LoseFragmentAtLordDone(f, true, LORD_COBRAHN) && (f.lost & LordBit(LORD_COBRAHN)));
        CHECK(!LoseFragmentAtLordDone(f, true, LORD_COBRAHN));
        CHECK(ApplyFragmentReport(f, true, LORD_COBRAHN, S::NotStarted, 0) == FRAGMENT_REFUSED && f.Count() == 1);
        CHECK(ApplyFragmentReport(f, true, LORD_ANACONDRA, S::Done, 0) == FRAGMENT_REFUSED);
        CHECK(!LoseFragmentAtLordDone(f, false, LORD_SERPENTIS));
        CHECK(FragmentMarkerStacks(true, f) == 1);
        // reload: killed, lost and carried survive; a lord DONE in the save with a live Fragment is lost
        s.fragments = f;
        s.states[BOSS_PYTHAS] = S::Done;
        s.states[BOSS_COBRAHN] = S::Done;
        WcSave r = Reloaded(s, true);
        CHECK(r.fragments.killed == f.killed && r.fragments.lost == f.lost && r.fragments.Count() == 1);
        s.states[BOSS_SERPENTIS] = S::Done;     // a restart between his death and the instance's write
        r = Reloaded(s, true);
        CHECK((r.fragments.lost & LordBit(LORD_SERPENTIS)) && r.fragments.Count() == 1);
        // a corrupt save: killed and lost never overlap, masks stay 4 bits, damage stays below the full health
        s = WcSave{};
        s.fragments.killed = 0xFF;
        s.fragments.lost = 0xFF;
        r = Reloaded(s, true);
        CHECK(r.fragments.killed == kLordMaskAll && r.fragments.lost == 0 && r.fragments.Count() == 4);
        s = WcSave{};
        s.fragments.damage[LORD_ANACONDRA] = 90000;
        r = Reloaded(s, true);
        CHECK(r.fragments.Health(LORD_ANACONDRA) == 1);
        // every order of four kills reaches 4, with a reload between
        std::array<std::uint32_t, kLordCount> order{ { 0, 1, 2, 3 } };
        do
        {
            WcSave run;
            for (std::uint32_t lord : order)
            {
                CHECK(ApplyFragmentReport(run.fragments, true, lord, S::InProgress, 4000) == FRAGMENT_CARRIED);
                run = Reloaded(run, true);
                CHECK(ApplyFragmentReport(run.fragments, true, lord, S::InProgress, 0) == FRAGMENT_KILLED);
                run.states[kLordSlot[lord]] = S::Done;
                run = Reloaded(run, true);
            }
            CHECK(run.fragments.Count() == 4 && run.fragments.lost == 0 && run.awakening == AWAKE_WAITING);
        } while (std::next_permutation(order.begin(), order.end()));
        // the GM's count
        for (std::uint32_t n = 0; n <= kLordCount + 1; ++n)
            CHECK(GmFragments(n).Count() == std::min(n, kLordCount) && GmFragments(n).lost == 0);
        // the Fragment ring is 15 yd from the arrival
        for (std::uint32_t i = 0; i < kFragmentBearings * 2; ++i)
        {
            Vec2 const p = FragmentCandidate(Vec2{ 10.f, 20.f }, i);
            CHECK(std::fabs(std::hypot(p.x - 10.f, p.y - 20.f) - kFragmentFromArrivalYd) < 0.01f);
        }
    }

    void TestHardMode()
    {
        // the second gossip: heroic, four Fragments, four lords, Waiting, Mutanus neither fighting nor DONE
        CHECK(HardModeOffered(true, 4, 4, AWAKE_WAITING, S::NotStarted));
        CHECK(!HardModeOffered(false, 4, 4, AWAKE_WAITING, S::NotStarted));
        CHECK(!HardModeOffered(true, 3, 4, AWAKE_WAITING, S::NotStarted));
        CHECK(!HardModeOffered(true, 4, 3, AWAKE_WAITING, S::NotStarted));
        for (std::uint32_t state : { AWAKE_IDLE, AWAKE_FLYING, AWAKE_RITUAL, AWAKE_FIGHT, AWAKE_DONE })
            CHECK(!HardModeOffered(true, 4, 4, state, S::NotStarted));
        CHECK(!HardModeOffered(true, 4, 4, AWAKE_WAITING, S::InProgress));
        CHECK(!HardModeOffered(true, 4, 4, AWAKE_WAITING, S::Done));
        // armed, the plain wake goes; after a wipe the second gossip shows again (Waiting, slot 7 NOT_STARTED)
        CHECK(PlainWakeOffered(AWAKE_WAITING, 0) && !PlainWakeOffered(AWAKE_WAITING, 1));
        CHECK(!PlainWakeOffered(AWAKE_FIGHT, 0));
        // R-1-MU n2: a flag the count cannot back (a GM arm below four) leaves the plain wake; never an empty menu
        CHECK(!PlainWakeOffered(AWAKE_WAITING, 1, true) && PlainWakeOffered(AWAKE_WAITING, 1, false));
        CHECK(PlainWakeOffered(AWAKE_WAITING, 0, false) && !PlainWakeOffered(AWAKE_RITUAL, 1, false));
        for (std::uint32_t count = 0; count <= kLordCount; ++count)
        {
            bool const wakeAll = HardModeOffered(true, count, 4, AWAKE_WAITING, S::NotStarted);
            CHECK(PlainWakeOffered(AWAKE_WAITING, 1, wakeAll) != wakeAll);
        }
        CHECK(HardModeOffered(true, 4, 4, AwakeningOnMutanusState(AWAKE_FIGHT, S::NotStarted), S::NotStarted));
        // the verdict and the loot bit (rule 1: at the verdict, never at the death)
        CHECK(HardModeArmed(true, 1, kVerdictArmed) && !HardModeArmed(true, 1, kVerdictPlain));
        CHECK(!HardModeArmed(false, 1, kVerdictArmed) && !HardModeArmed(true, 0, kVerdictArmed));
        CHECK(HardModeLootLit(true, S::InProgress) && !HardModeLootLit(true, S::Done) && !HardModeLootLit(false,
            S::InProgress));
        CHECK(GmHardModeAllowed(true, S::NotStarted, 1) && !GmHardModeAllowed(false, S::NotStarted, 1));
        CHECK(GmHardModeAllowed(false, S::NotStarted, 0) && !GmHardModeAllowed(true, S::InProgress, 0));
        CHECK(!GmHardModeAllowed(true, S::Done, 1));
        // the stand-down after a wipe (s10 U8 B): heroic, armed, Waiting, Mutanus neither fighting nor DONE
        CHECK(HardModeStandDownAllowed(true, 1, AWAKE_WAITING, S::NotStarted));
        CHECK(!HardModeStandDownAllowed(false, 1, AWAKE_WAITING, S::NotStarted));
        CHECK(!HardModeStandDownAllowed(true, 0, AWAKE_WAITING, S::NotStarted));
        CHECK(!HardModeStandDownAllowed(true, 1, AWAKE_RITUAL, S::NotStarted));
        CHECK(!HardModeStandDownAllowed(true, 1, AWAKE_WAITING, S::InProgress));
        CHECK(!HardModeStandDownAllowed(true, 1, AWAKE_WAITING, S::Done));
        // the flag x reload: heroic keeps it through a wipe; normal never has it; slot 9 needs Mutanus DONE and it
        WcSave s;
        s.hardMode = 1;
        CHECK(Reloaded(s, true).hardMode == 1 && Reloaded(s, false).hardMode == 0);
        s.states[BOSS_WAKE_ALL] = S::Done;
        CHECK(Reloaded(s, true).states[BOSS_WAKE_ALL] == S::NotStarted);
        s.states[BOSS_MUTANUS] = S::Done;
        CHECK(Reloaded(s, true).states[BOSS_WAKE_ALL] == S::Done);
        s.hardMode = 0;
        CHECK(Reloaded(s, true).states[BOSS_WAKE_ALL] == S::NotStarted);
        CHECK(Health::kWakeAll >= Health::kMutanus.heroic && Health::kWakeAllEctoplasm
            >= Health::kNightmareEctoplasm.heroic);
    }

    void TestRareAndLook()
    {
        CHECK(kRarePresentPct == 15);
        for (std::uint32_t roll : { R::Unrolled, R::Present, R::Absent, 7u })
        {
            WcSave s;
            s.rareRoll = roll;
            WcSave const r = Reloaded(s, false);
            CHECK(r.rareRoll == (roll <= R::Absent ? roll : R::Unrolled));
            CHECK(Reloaded(r, true).rareRoll == r.rareRoll);    // a restart never rerolls
        }
        CHECK(RareHidden(R::Absent, S::NotStarted) && !RareHidden(R::Absent, S::Done));
        CHECK(!RareHidden(R::Present, S::NotStarted) && !RareHidden(R::Unrolled, S::NotStarted));
        CHECK(RareDespawnNow(R::Absent, S::NotStarted, true, false) && !RareDespawnNow(R::Absent, S::NotStarted, true,
            true));
        CHECK(DungeonKit::ResolveRoll(14, kRarePresentPct) == R::Present
            && DungeonKit::ResolveRoll(15, kRarePresentPct) == R::Absent);
        for (std::uint32_t look = 0; look < kDreamLookCount + 2; ++look)
        {
            WcSave s;
            s.dreamLook = look;
            CHECK(Reloaded(s, false).dreamLook == (look < kDreamLookCount ? look : 0));
        }
        // one full run round-trips exactly
        WcSave s;
        for (std::uint32_t slot : kLordSlot)
            s.states[slot] = S::Done;
        s.states[BOSS_MUTANUS] = S::Done;
        s.states[BOSS_WAKE_ALL] = S::Done;
        s.awakening = AWAKE_DONE;
        s.fragments = GmFragments(4);
        s.hardMode = 1;
        s.rareRoll = R::Present;
        s.dreamLook = 2;
        CHECK(SameSave(Reloaded(s, true), s));
    }

    void TestLedge()
    {
        // the lip and the drop spot are on the main side; the landing is on the pad, never the main side
        CHECK(MainSideNearLip(kLedgeLip.x, kLedgeLip.y, kLedgeLip.z));
        CHECK(MainSideNearLip(kDropSpot.x, kDropSpot.y, kDropSpot.z));
        CHECK(OnPad(kLedgeLanding.x, kLedgeLanding.y, kLedgeLanding.z));
        CHECK(!MainSideNearLip(kLedgeLanding.x, kLedgeLanding.y, kLedgeLanding.z));
        // NM's 7 yd/s landing is on the pad; the walker's fall (47 yd down) is not
        CHECK(OnPad(-286.84f, 1.73f, -64.18f) && !OnPad(-286.7f, 2.0f, -105.5f));
        // the island holds the pad, Serpentis and Verdan, not the lip
        CHECK(OnIsland(kLedgeLanding.x, kLedgeLanding.y, kLedgeLanding.z));
        CHECK(OnIsland(kSerpentisSpawn.x, kSerpentisSpawn.y, kSerpentisSpawn.z));
        CHECK(OnIsland(kVerdanSpawn.x, kVerdanSpawn.y, kVerdanSpawn.z));
        CHECK(!OnIsland(kLedgeLip.x, kLedgeLip.y, kLedgeLip.z));
        CHECK(!OnIsland(kPoolLanding.x, kPoolLanding.y, kPoolLanding.z));
        // a bot 25 yd from the lip is not helped up
        CHECK(!MainSideNearLip(kLedgeLip.x - 25.f, kLedgeLip.y, kLedgeLip.z));
        // the shaft: both DC points are at its top; the pool holds the landing; the top is not the pool
        CHECK(AtShaftTop(kShaftMouth.x, kShaftMouth.y, kShaftMouth.z) && AtShaftTop(kShaftLip.x, kShaftLip.y,
            kShaftLip.z));
        CHECK(!AtShaftTop(kShaftMouth.x, kShaftMouth.y, -105.f));
        CHECK(InPool(kPoolLanding.x, kPoolLanding.y, kPoolLanding.z) && !InPool(kShaftMouth.x, kShaftMouth.y,
            kShaftMouth.z));
        CHECK(!AtShaftTop(kVerdanSpawn.x, kVerdanSpawn.y, kVerdanSpawn.z));
        // the up rule: a landing within 3 s of the main side fires once
        CHECK(LedgeUpFires(true, false, 0) && LedgeUpFires(true, false, kLedgeMainRecentMs));
        CHECK(!LedgeUpFires(true, false, kLedgeMainRecentMs + 1) && !LedgeUpFires(true, true, 0)
            && !LedgeUpFires(false, false, 0));
        CHECK(kLedgePollMs == 500 && kLedgeStaggerMs == 400 && kSlowFallMs == 15000 && kLedgeBotRadiusYd == 20.f);

        // R-1-S m2: the top is the opening's whole rim (8 yd round the mouth, DC's lip 7.2 yd off inside it), at the
        // shelf's height; the lethal island edge by the hole (NM ways down: (-48.5, 40.5), a 72.8 yd fall) is in it
        CHECK(Dist2D(kShaftLip.x, kShaftLip.y, kShaftMouth) < kShaftTopRadiusYd);
        CHECK(AtShaftTop(-48.5f, 40.5f, -32.9f) && AtShaftTop(kShaftMouth.x + 7.5f, kShaftMouth.y, -29.f));
        CHECK(AtShaftTop(kShaftMouth.x, kShaftMouth.y - 7.9f, -30.f) && !AtShaftTop(kShaftMouth.x, kShaftMouth.y
            + 8.5f, -29.f));
        CHECK(!AtShaftTop(kShaftMouth.x + 7.5f, kShaftMouth.y, -40.f));
        // the column: anyone falling under the mouth, the top band and the pool excluded (Kresh's water stays clear)
        for (float z : { -34.f, -52.6f, -70.f, -99.5f })
            CHECK(InShaftColumn(kShaftMouth.x + 3.f, kShaftMouth.y - 3.f, z));
        CHECK(!InShaftColumn(kShaftMouth.x, kShaftMouth.y, -29.f) && !InShaftColumn(kShaftMouth.x, kShaftMouth.y,
            kPoolLanding.z) && !InShaftColumn(kShaftMouth.x + 6.5f, kShaftMouth.y, -60.f));
        CHECK(!InShaftColumn(kKreshSpawn.x, kKreshSpawn.y, kKreshSpawn.z));
        for (Vec2 const& p : kKreshPathPoints)
            CHECK(!InShaftColumn(p.x, p.y, -106.f));
        CHECK(!InShaftColumn(kVerdanSpawn.x, kVerdanSpawn.y, kVerdanSpawn.z));

        // R-1-S m1: the ways are level-triggered. A way is open while latched and a human was seen on its far side
        // within the hold; a bot at the near end moves once it is out of combat, never twice within the requeue
        CHECK(LedgeWayOpen(true, 0, kLedgeUpHoldMs) && LedgeWayOpen(true, kLedgeUpHoldMs, kLedgeUpHoldMs));
        CHECK(!LedgeWayOpen(true, kLedgeUpHoldMs + 1, kLedgeUpHoldMs) && !LedgeWayOpen(false, 0, kLedgeUpHoldMs));
        CHECK(LedgeWayOpen(true, kLedgeDownHoldMs, kLedgeDownHoldMs) && !LedgeWayOpen(true, kLedgeDownHoldMs + 1,
            kLedgeDownHoldMs));
        CHECK(kLedgeUpHoldMs == 120000 && kLedgeDownHoldMs == 30000 && kLedgeRequeueMs == 3000);
        std::uint32_t constexpr never = UINT32_MAX;
        CHECK(LedgeMoveDue(true, true, false, false, never));                        // at the lip, out of combat
        CHECK(!LedgeMoveDue(true, true, true, false, never));                        // in combat: waits ...
        CHECK(LedgeMoveDue(true, true, false, false, never));                        // ... and goes the poll it drops
        CHECK(!LedgeMoveDue(true, false, false, false, never));                      // not at the lip yet (late bot)
        CHECK(!LedgeMoveDue(false, true, false, false, never));                      // the way is shut
        CHECK(!LedgeMoveDue(true, true, false, true, never));                        // its move is queued
        CHECK(!LedgeMoveDue(true, true, false, false, kLedgeRequeueMs - 1));         // a jump still in the air
        CHECK(LedgeMoveDue(true, true, false, false, kLedgeRequeueMs));              // a failed jump retries
        // a bot that lags 25 yd behind is not at the near end; the same bot at the lip later is
        CHECK(!MainSideNearLip(kLedgeLip.x - 25.f, kLedgeLip.y, kLedgeLip.z)
            && MainSideNearLip(kLedgeLip.x - 5.f, kLedgeLip.y, kLedgeLip.z));
    }

    // R-1-FW m4, R-1-MU n3: the instance's dream backstop runs only when no fight runs, any section, any slot.
    void TestDreamBackstop()
    {
        BossStates states{};
        CHECK(DreamBackstopDue(states, false) && !DreamBackstopDue(states, true));     // a GM's own dream holds it
        for (std::uint32_t slot = 0; slot < kBossCount; ++slot)
        {
            BossStates fight{};
            fight[slot] = S::InProgress;
            CHECK(!DreamBackstopDue(fight, false));
            fight[slot] = S::Done;
            CHECK(DreamBackstopDue(fight, false));
            fight[slot] = S::Fail;
            CHECK(DreamBackstopDue(fight, false));
        }
        // a cleared run (every slot DONE) and a wipe's reset both wake whoever still dreams
        for (std::uint32_t& state : states)
            state = S::Done;
        CHECK(DreamBackstopDue(states, false));
        CHECK(kPhaseAwake == 1);
    }

    void TestRooms()
    {
        for (std::uint32_t slot = 0; slot < kBossSpots.size(); ++slot)
        {
            Point3 const& p = kBossSpots[slot];
            CHECK(ArenaFor(slot).Contains(p.XY(), p.z));
        }
        CHECK(ArenaFor(BOSS_WAKE_ALL).Contains(kMutanusStop.XY(), kMutanusStop.z));
        CHECK(NaralexChamberArena().Contains(kRitualSpot.XY(), kRitualSpot.z));
        CHECK(NaralexChamberArena().Contains(kNaralexBed.XY(), kNaralexBed.z));
        CHECK(ArenaFor(kBossCount).Empty());
        // Kresh's corridor holds his five points and the legs between them, in the water band only
        for (Vec2 const& p : kKreshPathPoints)
            CHECK(KreshArena().Contains(p, -106.f) && !KreshArena().Contains(p, -90.f));
        for (std::size_t i = 0; i + 1 < kKreshPathPoints.size(); ++i)
        {
            Vec2 const mid{ (kKreshPathPoints[i].x + kKreshPathPoints[i + 1].x) / 2.f,
                (kKreshPathPoints[i].y + kKreshPathPoints[i + 1].y) / 2.f };
            CHECK(KreshArena().Contains(mid, -105.f));
        }
        // the island halves: each lord in his own half, not the other's (ruling 23)
        CHECK(!VerdanArena().Contains(kSerpentisSpawn.XY(), kSerpentisSpawn.z));
        CHECK(!SerpentisArena().Contains(kVerdanSpawn.XY(), kVerdanSpawn.z));
        // the portals stand in their lords' rooms, about 15 yd off (NM "The Shared Dream")
        for (DreamPlan const& plan : kDreamPlans)
        {
            std::uint32_t const slot = kLordSlot[plan.lord];
            CHECK(ArenaFor(slot).Contains(plan.portal.XY(), plan.portal.z));
            float const d = Dist2D(plan.portal.x, plan.portal.y, kBossSpots[slot]);
            CHECK(d > 13.f && d < 17.f);
        }
        CHECK(NaralexChamberArena().Contains(kMutanusDreamPlan.portal.XY(), kMutanusDreamPlan.portal.z));
        // the starts: north at the entrance, south at ruling 24's spot, neither in a boss room
        for (FinderSection const& s : kFinderSections)
            for (std::uint32_t slot = 0; slot < kBossCount; ++slot)
                CHECK(!ArenaFor(slot).Contains(s.start.XY(), s.start.z));
        // the hidden Shambler is the one 28 yd from the south start (s7 #24 A)
        CHECK(kHiddenShamblerGuid == 45724);
        CHECK(Dist2D(-120.548f, -100.983f, kFinderSections[1].start) < 30.f);
    }

    void TestDreamPlans()
    {
        CHECK(kDreamPlans.size() == kLordCount);
        for (std::uint32_t lord = 0; lord < kLordCount; ++lord)
            CHECK(kDreamPlans[lord].lord == lord && kDreamPlans[lord].openMs == 10000
                && kDreamPlans[lord].everyMs == 30000);
        DreamPlan const& an = kDreamPlans[LORD_ANACONDRA];
        CHECK(an.places(false) == 1 && an.places(true) == 2 && an.dreamLimitMs(false) == 12000
            && an.dreamLimitMs(true) == 10000 && an.firstMs(false) == 20000 && an.firstMs(true) == 15000);
        DreamPlan const& co = kDreamPlans[LORD_COBRAHN];
        CHECK(co.places(false) == 1 && co.places(true) == 0 && co.dreamLimitMs(false) == 20000
            && co.dreamLimitMs(true) == 0 && co.firstMs(false) == 15000 && co.firstMs(true) == 0);
        DreamPlan const& py = kDreamPlans[LORD_PYTHAS];
        CHECK(py.places(false) == 1 && py.places(true) == 1 && py.dreamLimitMs(true) == 12000
            && py.firstMs(true) == 15000);
        DreamPlan const& se = kDreamPlans[LORD_SERPENTIS];
        CHECK(se.places(false) == 1 && se.places(true) == 2 && se.firstMs(false) == 20000);
        CHECK(kMutanusDreamPlan.lord == kLordCount && kMutanusDreamPlan.places(false) == 1
            && kMutanusDreamPlan.places(true) == 2 && kMutanusDreamPlan.firstMs(false) == 15000);
        CHECK(kPortalHumansFirstMs == 3000 && kPortalHumansFirstMs < kPortalOpenMs);
    }

    void TestHealth()
    {
        struct Row
        {
            float modifier;
            std::uint32_t base;
            std::uint32_t built;
        };
        for (Row const& r : { Row{ HealthModifier::kAnacondra, kBaseHealthPaladin20, Health::kAnacondra.normal },
            Row{ HealthModifier::kKresh, kBaseHealthWarrior20, Health::kKresh.normal },
            Row{ HealthModifier::kCobrahn, kBaseHealthPaladin20, Health::kCobrahn.normal },
            Row{ HealthModifier::kPythas, kBaseHealthPaladin20, Health::kPythas.normal },
            Row{ HealthModifier::kSkum, kBaseHealthWarrior20, Health::kSkum.normal },
            Row{ HealthModifier::kFaerieDragon, kBaseHealthWarrior19, Health::kFaerieDragon.normal },
            Row{ HealthModifier::kSerpentis, kBaseHealthPaladin20, Health::kSerpentis.normal },
            Row{ HealthModifier::kVerdan, kBaseHealthWarrior20, Health::kVerdan.normal },
            Row{ HealthModifier::kMutanus, kBaseHealthWarrior20, Health::kMutanus.normal } })
        {
            // the engine's ceil(base x modifier): at least the built health, within 5 of it
            double const health = std::ceil(double(r.base) * double(r.modifier) - 1e-6);
            CHECK(health >= double(r.built) && health <= double(r.built) + 5.0);
        }
        // normal = the spec x2.0 (s3.6)
        CHECK(Health::kAnacondra.normal == 2 * 14000 && Health::kMutanus.normal == 2 * 19000
            && Health::kFaerieDragon.normal == 2 * 8000);
        CHECK(kReferenceNormal20.nonTank == 1300 && kReferenceHeroic.tank == 4110 && kWarningFloorMs == 1500);
    }

    // Rule 76: what each part of the instance reads. A section's part reads only its own slots and data, the
    // instance's awakening and Fragment fields, or nothing of another section; the full-clear parts (the awakening,
    // the Fragments, the hard mode) read the four lords of both sections by design. Serpentis's line at Cobrahn's
    // death is the stock flavor yell (no mechanic), listed as such.
    void TestSectionsApart()
    {
        std::uint32_t constexpr kSlotRef = 1000;
        std::uint32_t constexpr kNone = 0xFFFFFFFFu;
        struct Reader
        {
            char const* name;
            std::uint32_t section;
            std::array<std::uint32_t, 10> reads;
        };
        auto owner = [](std::uint32_t ref) -> std::uint32_t
        {
            if (ref >= kSlotRef)
                return SectionOf(ref - kSlotRef);
            switch (ref)
            {
                case DATA_RARE_ROLL:
                    return SECTION_SOUTH;
                case DATA_DREAM_LOOK:
                    return SECTION_NONE;
                default:
                    return SECTION_FULL;    // the awakening, the Fragments and the hard mode
            }
        };
        auto sharedField = [](std::uint32_t ref)
        {
            return ref == DATA_AWAKENING || ref == DATA_FANG_LORDS_DONE || ref == DATA_FRAGMENT_COUNT
                || ref == DATA_FRAGMENT_KILLED || ref == DATA_FRAGMENT_LOST
                || (ref >= DATA_FRAGMENT_HEALTH_BASE && ref < DATA_FRAGMENT_HEALTH_BASE + kLordCount);
        };
        auto staysApart = [&](Reader const& r)
        {
            for (std::uint32_t ref : r.reads)
            {
                if (ref == kNone)
                    continue;
                std::uint32_t const s = owner(ref);
                if (r.section == SECTION_FULL || s == r.section || s == SECTION_NONE || sharedField(ref))
                    continue;
                return false;
            }
            return true;
        };
        std::array<Reader, 6> const readers{ {
            { "rare", SECTION_SOUTH, { { DATA_RARE_ROLL, kSlotRef + BOSS_FAERIE_DRAGON, kNone, kNone, kNone, kNone,
                kNone, kNone, kNone, kNone } } },
            { "fragments", SECTION_FULL, { { DATA_FRAGMENT_COUNT, DATA_FRAGMENT_KILLED, DATA_FRAGMENT_LOST,
                kSlotRef + BOSS_ANACONDRA, kSlotRef + BOSS_COBRAHN, kSlotRef + BOSS_PYTHAS, kSlotRef + BOSS_SERPENTIS,
                kNone, kNone, kNone } } },
            { "awakening", SECTION_FULL, { { DATA_AWAKENING, kSlotRef + BOSS_ANACONDRA, kSlotRef + BOSS_COBRAHN,
                kSlotRef + BOSS_PYTHAS, kSlotRef + BOSS_SERPENTIS, kSlotRef + BOSS_MUTANUS, kNone, kNone, kNone,
                kNone } } },
            { "hard-mode", SECTION_FULL, { { DATA_HARD_MODE, DATA_HARD_MODE_VERDICT, DATA_FRAGMENT_COUNT,
                DATA_AWAKENING, kSlotRef + BOSS_MUTANUS, kSlotRef + BOSS_WAKE_ALL, kNone, kNone, kNone, kNone } } },
            // a lord's dream reads his own slot and the shared Fragment fields
            { "anacondra-dream", SECTION_NORTH, { { kSlotRef + BOSS_ANACONDRA, DATA_FRAGMENT_HEALTH_BASE,
                DATA_DREAM_LOOK, kNone, kNone, kNone, kNone, kNone, kNone, kNone } } },
            { "pythas-dream", SECTION_SOUTH, { { kSlotRef + BOSS_PYTHAS, DATA_FRAGMENT_HEALTH_BASE + 2,
                DATA_FRAGMENT_COUNT, DATA_DREAM_LOOK, kNone, kNone, kNone, kNone, kNone, kNone } } },
        } };
        for (Reader const& r : readers)
            CHECK(staysApart(r));
        Reader const leak{ "leak", SECTION_NORTH, { { kSlotRef + BOSS_SKUM, kNone, kNone, kNone, kNone, kNone, kNone,
            kNone, kNone, kNone } } };
        CHECK(!staysApart(leak));
        Reader const leakRare{ "leak-rare", SECTION_NORTH, { { DATA_RARE_ROLL, kNone, kNone, kNone, kNone, kNone,
            kNone, kNone, kNone, kNone } } };
        CHECK(!staysApart(leakRare));
        // the respawn hold: every spawned boss by its own slot, once; Mutanus is summoned
        std::set<std::uint32_t> guids;
        std::set<std::uint32_t> slots;
        for (BossSpawn const& b : kBossSpawns)
        {
            CHECK(guids.insert(b.guid).second && slots.insert(b.slot).second);
            CHECK(b.slot != BOSS_MUTANUS && b.slot != BOSS_WAKE_ALL);
        }
        CHECK(slots.size() == 8 && guids.count(kFaerieDragonSpawnGuid) == 1);
    }

    void TestNoAssistInEveryBossFile()
    {
        std::filesystem::path const dir = SourceDir();
        CHECK(std::filesystem::is_directory(dir));
        std::set<std::string> listed;
        for (char const* file : kBossFiles)
        {
            listed.insert(file);
            if (!std::filesystem::exists(dir / file))
                continue;   // a boss WP still in flight
            std::string const text = ReadFile(dir / file);
            std::size_t bosses = Count(text, "\nstruct boss_");
            std::size_t checked = 0;
            for (std::size_t at = text.find("\nstruct boss_"); at != std::string::npos;
                at = text.find("\nstruct boss_", at + 1))
            {
                std::size_t const eol = text.find('\n', at + 1);
                if (eol != std::string::npos && text[eol - 1] == ';')
                {
                    --bosses;   // a forward declaration
                    continue;
                }
                std::size_t const next = text.find("\nstruct ", at + 1);
                std::string const body = text.substr(at, next == std::string::npos ? std::string::npos : next - at);
                std::size_t const update = body.find("void UpdateAI(");
                CHECK(update != std::string::npos);
                if (update == std::string::npos)
                    continue;
                std::size_t const victim = body.find("UpdateVictim()", update);
                std::size_t const call = body.find("WailingCavernsRework::NoAssist(me);", update);
                CHECK(call != std::string::npos && (victim == std::string::npos || call < victim));
                ++checked;
            }
            CHECK(bosses >= 1);
            CHECK(checked == bosses);
        }
        for (auto const& entry : std::filesystem::directory_iterator(dir))
        {
            std::string const name = entry.path().filename().string();
            if (name.rfind("boss_", 0) == 0 && entry.path().extension() == ".cpp")
                CHECK(listed.count(name) == 1);
        }
    }

    void TestInstanceSource()
    {
        std::string const text = ReadFile(SourceDir() / "instance_wailing_caverns_rework.cpp");
        CHECK(!text.empty());
        CHECK(Count(text, "InstanceMapScript(kInstanceScriptName, MAP_WAILING_CAVERNS)") == 1);
        CHECK(Count(text, "SetBossNumber(kBossCount)") == 1);
        CHECK(Count(text, "SetHeaders(kSaveHeader)") == 1);
        CHECK(Count(text, "RegisterBossSpawn(spawn.guid, spawn.slot)") == 1);
        CHECK(Count(text, "BossStateChangeAllowed(before, uint32(state), _gmSlotWrite)") == 1);
        CHECK(Count(text, "ParseWcSave(in, save, Heroic(), GetCompletedEncounterMask())") == 1);
        CHECK(Count(text, "ForceBossState(BOSS_WAKE_ALL, DONE)") == 1);
        CHECK(Count(text, "FlightStarts(_awakening, lords)") == 1);
        CHECK(Count(text, "LoseFragmentAtLordDone(_fragments, Heroic(), lord)") == 1);
        CHECK(Count(text, "AwakeningOnMutanusState(_awakening, uint32(state))") == 1);
        CHECK(Count(text, "DungeonKit::RollOnce(this, DATA_RARE_ROLL, kRarePresentPct)") == 1);
        CHECK(Count(text, "kFlightWatchdogMs") == 1);
        // CLEAR1-DIAG-KRESH: the Disciple's flight is a straight line (the core paths point moves over the navmesh
        // otherwise), cleared on every way out of the flight (EndFlightLook)
        CHECK(Count(text, "disciple->AddUnitState(UNIT_STATE_IGNORE_PATHFINDING);") == 1);
        CHECK(Count(text, "disciple->ClearUnitState(UNIT_STATE_IGNORE_PATHFINDING);") == 1);
        // the stock side effects moved here; the stock instance is never registered by the module
        CHECK(Count(text, "Talk(kSaySerpentisOnCobrahn)") == 1 && Count(text, "Talk(kSayDiscipleFourLords)") == 1);
        CHECK(Count(text, "AddSC_instance_wailing_caverns()") == 0);
        CHECK(Count(text, "JustDied(") == 0);    // the instance never rides a boss's death hook (rule 1)
        // the loot bit at the verdict; the marker on enter and at each kill; bots-only groups left to DC
        CHECK(Count(text, "DungeonKit::SetHardModeLoot(") == 1);
        CHECK(Count(text, "ApplyFragmentMarker(player);") == 1 && Count(text, "MarkAllPlayers();") >= 2);
        // only a human member opens a way (R-1-S m1); the dream backstop at the watch and at the GM reset (R-1-FW m4)
        CHECK(Count(text, "if (!group || IsBotPlayer(player))") == 1);
        CHECK(Count(text, "LedgeMoveDue(true, atNearEnd, bot->IsInCombat(), pending, sinceMove)") == 1);
        CHECK(Count(text, "if ((atTop || falling) && !player->HasAura(SPELL_LEDGE_SLOW_FALL))") == 1);
        CHECK(Count(text, "if (DreamBackstopDue(States(), _gmDreamHold))") == 1);
        CHECK(Count(text, "WakeEveryDreamer(\"gm-reset\");") == 1);
        CHECK(Count(text, "DungeonKit::StripDream(player, why)") == 1);
        std::string const loader = ReadFile(SourceDir().parent_path() / "dungeon_bosses_loader.cpp");
        for (char const* call : { "    AddSC_wailing_caverns_kit();", "    AddSC_instance_wailing_caverns_rework();",
            "    AddSC_dungeon_bosses_wailing_commandscript();" })
            CHECK(Count(loader, call) == 1);
        std::string const kit = ReadFile(SourceDir() / "WailingCavernsKit.cpp");
        CHECK(Count(kit, "RegisterDungeonReworkGameObjectAI(go_wc_dwell_object") == 1);
        CHECK(Count(kit, "rule.nonTank = false;") == 1);
        CHECK(Count(kit, "urand(0, kFragmentBearings - 1)") == 1);
        CHECK(Count(kit, "IsBotPlayer(player) || player->IsInCombat()") == 1);
        CHECK(Count(kit, "DungeonKit::AddSC_dungeon_kit_dream();") == 1);     // the sweeps and the Fragment's AI
        std::string const command = ReadFile(SourceDir() / "WailingCavernsTestCommand.cpp");
        CHECK(Count(command, "shell.mapId = kMapWailingCaverns;") == 1);
        CHECK(Count(command, "{ \"enter\", HandleDreamEnter,") == 1);
        CHECK(Count(command, "{ \"wake\", HandleDreamWake,") == 1);
        CHECK(Count(command, "SetData(DATA_GM_DREAM_HOLD, 1);") == 1
            && Count(command, "SetData(DATA_GM_DREAM_HOLD, 0);") == 1);
        CHECK(Count(kit, "instance->GetData(DATA_HARD_MODE_OFFERED) != 0);") == 1);   // R-1-MU n2: the plain wake's
    }
}

int main()
{
    TestSlotsAndIds();
    TestSlices();
    TestEverySlotReload();
    TestLegacySave();
    TestAwakeningEveryOrder();
    TestFragments();
    TestHardMode();
    TestRareAndLook();
    TestLedge();
    TestDreamBackstop();
    TestRooms();
    TestDreamPlans();
    TestHealth();
    TestSectionsApart();
    TestNoAssistInEveryBossFile();
    TestInstanceSource();
    return Report("wailing_caverns_test");
}
