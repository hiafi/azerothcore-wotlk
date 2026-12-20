// Host tests for the shared kit's two-world additions (Sunken Temple KT-ST, handoff section 3.11 P13, rule 146; F49,
// F50): DungeonKitDreamLogic.h's "side" and "present" (SideOf, Present, SideTakes, HealCrosses, SideCount,
// NobodyAwake, every side combination of WC LESSONS 7.1), BothWorldsReach (the both-world hit's reach) and the
// stand-in rules (StandInMayTouch, StandInShouldSnap, StandInKeeps), and the engine files' pins: HitBothWorlds moved
// to the kit with Wailing Caverns re-exporting it, and the stand-in's safety flags, follow, drop and wake order.
#include "DungeonKitDreamLogic.h"
#include "check.h"
#include <cmath>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

using namespace DungeonKit;

namespace
{
    std::string ReadFile(std::filesystem::path const& path)
    {
        std::ifstream in(path);
        std::stringstream text;
        text << in.rdbuf();
        return text.str();
    }

    std::size_t Count(std::string const& text, std::string const& what)
    {
        std::size_t n = 0;
        for (std::size_t at = text.find(what); at != std::string::npos; at = text.find(what, at + what.size()))
            ++n;
        return n;
    }

    bool Near(float a, float b)
    {
        return std::fabs(a - b) < 1e-4f;
    }

    std::filesystem::path Src()
    {
        return std::filesystem::path(__FILE__).parent_path().parent_path() / "src";
    }

    void TestSideAndPresent()
    {
        CHECK(SideOf(true) == DreamSide::Dream);
        CHECK(SideOf(false) == DreamSide::Awake);

        PresenceSeen s;
        CHECK(Present(s));                          // a dreamer is present too: Present never reads the phase
        s.alive = false;
        CHECK(!Present(s));                         // dead in the dream: not present
        s = {};
        s.gameMaster = true;
        CHECK(!Present(s));
        s = {};
        s.sameMap = false;
        CHECK(!Present(s));
        s = {};
        s.found = false;
        CHECK(!Present(s));

        // a shape's world against a player's side
        CHECK(SideTakes(DreamSide::Both, DreamSide::Awake) && SideTakes(DreamSide::Both, DreamSide::Dream));
        CHECK(SideTakes(DreamSide::Dream, DreamSide::Dream) && !SideTakes(DreamSide::Dream, DreamSide::Awake));
        CHECK(SideTakes(DreamSide::Awake, DreamSide::Awake) && !SideTakes(DreamSide::Awake, DreamSide::Dream));

        // MC1, RB-154: heals and sight never cross worlds (the healer in the other world has no sight of the tank)
        CHECK(HealCrosses(DreamSide::Awake, DreamSide::Awake));
        CHECK(HealCrosses(DreamSide::Dream, DreamSide::Dream));
        CHECK(!HealCrosses(DreamSide::Awake, DreamSide::Dream));
        CHECK(!HealCrosses(DreamSide::Dream, DreamSide::Awake));
    }

    // WC LESSONS 7.1: every player in the dream, every player dead in the dream, one in and one out.
    void TestNobodyAwake()
    {
        SideCount all;
        for (int i = 0; i < 5; ++i)
            all.Add(DreamSide::Dream);
        CHECK(all.Present() == 5 && NobodyAwake(all));         // everyone dreams: nobody awake

        SideCount none;                                         // everyone dead (nobody present): a wipe, not a hold
        CHECK(none.Present() == 0 && !NobodyAwake(none));

        SideCount mixed;
        mixed.Add(DreamSide::Dream);
        mixed.Add(DreamSide::Awake);
        CHECK(mixed.awake == 1 && mixed.dream == 1 && !NobodyAwake(mixed));

        SideCount awake;
        awake.Add(DreamSide::Awake);
        CHECK(!NobodyAwake(awake));

        // Morphaz's Lucid Dreaming: tank and healer in the fire stay awake, three DPS dream
        SideCount lucid;
        lucid.Add(DreamSide::Awake);
        lucid.Add(DreamSide::Awake);
        for (int i = 0; i < 3; ++i)
            lucid.Add(DreamSide::Dream);
        CHECK(!NobodyAwake(lucid) && lucid.Present() == 5);
    }

    void TestBothWorldsReach()
    {
        BothWorldsReach r;
        CHECK(r.targets == 0 && Near(r.radiusYd, 0.f));
        r.Add(5.f, -2.f);
        CHECK(r.targets == 1 && Near(r.radiusYd, 15.f) && Near(r.zToleranceYd, 12.f));
        r.Add(20.f, 1.f);                           // farther: the radius grows, the height stays
        CHECK(Near(r.radiusYd, 30.f) && Near(r.zToleranceYd, 12.f));
        r.Add(2.f, 6.f);                            // nearer, higher: the height grows
        CHECK(Near(r.radiusYd, 30.f) && Near(r.zToleranceYd, 16.f) && r.targets == 3);
        CHECK(Near(kBothWorldsMarginYd, 10.f));     // Wailing Caverns' kMarginYd, unchanged by the move
    }

    void TestStandInRules()
    {
        StandInToucher t;                           // a present awake human
        CHECK(StandInMayTouch(t, true) && StandInMayTouch(t, false));
        t.bot = true;                               // S:919: bots never wake a dreamer
        CHECK(!StandInMayTouch(t, true) && StandInMayTouch(t, false));
        t = {};
        t.dreaming = true;                          // a dreamer cannot touch the waking world
        CHECK(!StandInMayTouch(t, true) && !StandInMayTouch(t, false));
        t = {};
        t.present = false;
        CHECK(!StandInMayTouch(t, false));
        t = {};
        t.isTheDreamer = true;
        CHECK(!StandInMayTouch(t, false));

        CHECK(!StandInShouldSnap(0.9f, 0.f, 1.f));
        CHECK(StandInShouldSnap(1.1f, 0.f, 1.f));
        CHECK(StandInShouldSnap(0.f, -1.5f, 1.f));  // a drop below counts as a move

        CHECK(StandInKeeps(true, true));
        CHECK(!StandInKeeps(true, false));          // woke (any reason): the stand-in goes
        CHECK(!StandInKeeps(false, true));          // died or left
    }

    void TestEngineSource()
    {
        std::filesystem::path const kit = Src() / "Kit";
        std::string const dreamH = ReadFile(kit / "DungeonKitDream.h");
        std::string const dream = ReadFile(kit / "DungeonKitDream.cpp");
        std::string const wakeH = ReadFile(kit / "DungeonKitDreamWake.h");
        std::string const wake = ReadFile(kit / "DungeonKitDreamWake.cpp");
        CHECK(!dreamH.empty() && !dream.empty() && !wakeH.empty() && !wake.empty());

        // rule 146: "present" is one function; the side reads the registered Dreaming auras
        CHECK(Count(dream, "DreamSide SideOf(Unit const* unit)") == 1);
        CHECK(Count(dream, "return SideOf(IsDreaming(unit));") == 1);
        CHECK(Count(dream, "bool IsPresent(Creature const* owner, Player const* player)") == 1);
        CHECK(Count(dream, "return Present(seen);") == 1);

        // F49: the both-world hit's shape, as Wailing Caverns had it (RunOut from the owner, exact targets, no
        // telegraph, warn 0, both phases)
        CHECK(Count(dream, "Mechanic::RunOut(me, nullptr, reach.radiusYd, Milliseconds(0));") == 1);
        CHECK(Count(dream, "ref.Targets(found).From(BossMechanics::MeasuredFrom::Owner).NoTelegraph()"
            ".ZTolerance(reach.zToleranceYd)") == 1);
        CHECK(Count(dream, ".TankDamage(spec.tankPct >= 0.f ? spec.tankPct : spec.pct)") == 1);
        CHECK(Count(dream, "ApplySide(ref, DreamSide::Both, spec.dreamingAura, spec.dreamPhase, std::move(who));")
            == 1);
        CHECK(Count(dream, "if (!IsPresent(me, player))") == 1);

        // Wailing Caverns keeps its names: one re-export, both bosses forward to it, no local copy left
        std::filesystem::path const wc = Src() / "WailingCaverns";
        std::string const fang = ReadFile(wc / "FangLordDream.h");
        CHECK(Count(fang, "return DungeonKit::HitBothWorlds(owner, targets, pct, spellId, school, tag, SPELL_DREAMING, "
            "kPhaseDream);") == 1);
        for (char const* boss : { "boss_lord_cobrahn_rework.cpp", "boss_lady_anacondra_rework.cpp" })
        {
            std::string const text = ReadFile(wc / boss);
            CHECK(!text.empty());
            CHECK(Count(text, "return WailingCavernsRework::HitBothWorlds(me, targets, pct, spellId, school, tag);")
                == 1);
            CHECK(Count(text, "ApplyDreamSide(ref, DungeonKit::DreamSide::Both, who);") == 0);
            CHECK(Count(text, "float constexpr kMarginYd = 10.f;") == 0);
        }

        // F50: the stand-in is JustSummoned-safe (RB-155), in the waking world, and follows its dreamer
        CHECK(Count(wake, "standIn->SetPhaseMask(_spec.awakePhase ? _spec.awakePhase : kAwakePhase, true);") == 1);
        CHECK(Count(wake, "standIn->SetReactState(REACT_PASSIVE);") == 1);
        CHECK(Count(wake, "standIn->SetUnitFlag(UNIT_FLAG_NON_ATTACKABLE);") == 1);
        CHECK(Count(wake, "standIn->SetUnitFlag(UNIT_FLAG_NOT_SELECTABLE);") == 1);
        CHECK(Count(wake, "standIn->SetImmuneToAll(true);") == 1);
        CHECK(Count(wake, "standIn->SetControlled(true, UNIT_STATE_ROOT);") == 1);
        CHECK(Count(wake, "standIn->NearTeleportTo(") == 1);
        // only awake humans touch (S:919), and the wake runs after the touch poll, never inside its callback
        CHECK(Count(wake, "return StandInMayTouch(t, humansOnly) && (!base || base(who));") == 1);
        CHECK(Count(wake, "_touched.emplace_back(unit->GetGUID(), who->GetGUID());") == 1);
        std::size_t const poll = wake.find("_touch.Update(owner, diff);");
        std::size_t const wakeCall = wake.find("world.Wake(owner, dreamer, _spec.wakeAs)");
        CHECK(poll != std::string::npos && wakeCall != std::string::npos && poll < wakeCall);
        // the drop rule reads the world's dreamers and "present", and Clear despawns every stand-in
        CHECK(Count(wake, "if (!StandInKeeps(present, present && world.IsDreaming(dreamer)))") == 1);
        CHECK(Count(wake, "standIn->DespawnOrUnsummon();") == 2);
        // neither header is part of DungeonKit.h (dungeon-local names stay theirs)
        std::string const kitH = ReadFile(kit / "DungeonKit.h");
        CHECK(Count(kitH, "DungeonKitDream.h") == 0 && Count(kitH, "DungeonKitDreamWake.h") == 0);
    }
}

int main()
{
    TestSideAndPresent();
    TestNobodyAwake();
    TestBothWorldsReach();
    TestStandInRules();
    TestEngineSource();
    return Report("kit_dream_worlds_test");
}
