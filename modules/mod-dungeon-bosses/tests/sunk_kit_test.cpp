// Host tests for Sunken Temple's own kit (KT-ST, handoff section 3.11 P10): SunkenTempleKitLogic.h (the six Defender
// powers in the Altar's order, the stock entries, the designer's presets for a statue Defender on normal and heroic
// and Atal'alarion's taken powers, the bleed's stacks, Forked Lightning's chain, Shield Wall's front, the ward's
// heal, the taken cycle and PowerClock) and the engine file's pins (unavoidable hits with no Weakened, the bars,
// the bots' entries, every end path in Stop, the summary line).
#include "SunkenTempleKitLogic.h"
#include "check.h"
#include <cmath>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

using namespace SunkenTempleKit;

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

    void TestPowers()
    {
        CHECK(kDefenderPowerCount == 6);
        // the Altar's order: Gasher, Zul'Lor, Zolo, Loro, Hukku, Mijan
        CHECK(PowerAt(0) == DefenderPower::RendingStrikes && PowerAt(1) == DefenderPower::Frailty);
        CHECK(PowerAt(2) == DefenderPower::ForkedLightning && PowerAt(3) == DefenderPower::ShieldWall);
        CHECK(PowerAt(4) == DefenderPower::Volley && PowerAt(5) == DefenderPower::HealingWard);
        CHECK(!PowerAt(6).has_value());
        CHECK(std::string(DefenderName(DefenderPower::RendingStrikes)) == "gasher");
        CHECK(std::string(DefenderName(DefenderPower::HealingWard)) == "mijan");
        CHECK(std::string(PowerName(DefenderPower::ShieldWall)) == "shield-wall");
        // stock entries (FACTS-STOCK): 5712 Zolo, 5713 Gasher, 5714 Loro, 5715 Hukku, 5716 Zul'Lor, 5717 Mijan
        CHECK(PowerOfEntry(5712) == DefenderPower::ForkedLightning);
        CHECK(PowerOfEntry(5713) == DefenderPower::RendingStrikes);
        CHECK(PowerOfEntry(5714) == DefenderPower::ShieldWall);
        CHECK(PowerOfEntry(5715) == DefenderPower::Volley);
        CHECK(PowerOfEntry(5716) == DefenderPower::Frailty);
        CHECK(PowerOfEntry(5717) == DefenderPower::HealingWard);
        CHECK(!PowerOfEntry(5711).has_value() && !PowerOfEntry(0).has_value());
        std::uint8_t mask = 0;
        for (std::size_t i = 0; i < kDefenderPowerCount; ++i)
            mask |= PowerBit(*PowerAt(i));
        CHECK(mask == kAllDefenderPowers);
    }

    // The designer's table (spec "The Defenders outside the hard mode", "Hard mode"); rule 153: heroic >= normal.
    void TestPresets()
    {
        DefenderKit const n = StatueDefenderKit(false);
        DefenderKit const h = StatueDefenderKit(true);
        CHECK(Near(n.rending.pctPerStack, 0.5f) && n.rending.maxStacks == 5 && n.rending.tickMs == 2000);
        CHECK(Near(h.rending.pctPerStack, 1.f) && h.rending.maxStacks == 0);                 // no cap
        CHECK(Near(n.frailty.damageTakenPct, 15.f) && Near(h.frailty.damageTakenPct, 25.f));
        CHECK(n.frailty.castMs == 2000 && n.frailty.cadence.everyMs == 12000 && Near(n.frailty.radiusYd, 30.f));
        CHECK(n.frailty.durationMs == 15000);
        CHECK(Near(n.fork.pct, 20.f) && Near(h.fork.pct, 30.f) && Near(n.fork.forkYd, 8.f));
        CHECK(n.fork.cadence.everyMs == 10000 && n.fork.botSpread);
        CHECK(Near(n.wall.reducePct, 75.f) && Near(h.wall.reducePct, 75.f) && Near(n.wall.arcDeg, 180.f));
        CHECK(Near(n.volley.pct, 20.f) && Near(h.volley.pct, 40.f) && n.volley.castMs == 3000);
        CHECK(n.volley.cadence.everyMs == 12000);
        CHECK(n.ward.cadence.everyMs == 15000 && Near(n.ward.healPct, 3.f) && n.ward.tickMs == 2000);
        CHECK(n.ward.lifeMs == 30000 && n.ward.wardHealth == 2000);
        CHECK(h.ward.lifeMs == 0 && h.ward.wardHealth == 5000);                             // until killed
        // floors (rule 153)
        CHECK(h.rending.pctPerStack >= n.rending.pctPerStack && h.frailty.damageTakenPct >= n.frailty.damageTakenPct);
        CHECK(h.fork.pct >= n.fork.pct && h.volley.pct >= n.volley.pct && h.ward.wardHealth >= n.ward.wardHealth);
        // presets carry no ids: the caller sets its own slice's
        CHECK(!n.rending.bleedSpell && !n.frailty.castSpell && !n.volley.castSpell && !n.ward.wardEntry);

        DefenderKit const t = TakenDefenderKit();
        CHECK(t.frailty.cadence.everyMs == 20000 && t.volley.cadence.everyMs == 20000);
        CHECK(t.fork.cadence.everyMs == 10000 && t.ward.cadence.everyMs == 20000 && t.rending.cadence.everyMs == 20000);
        CHECK(Near(t.ward.healPct, 1.f));
        CHECK(Near(t.volley.pct, h.volley.pct) && Near(t.fork.pct, h.fork.pct));             // heroic values
        CHECK(Near(t.frailty.damageTakenPct, h.frailty.damageTakenPct) && t.rending.maxStacks == 0);
        // his cycle: Frailty at 0, Lightning at 4 (and 14), the ward at 10, the bleed at 16, the Volley at 17
        CHECK(kTakenCycleMs == 20000);
        CHECK(t.frailty.cadence.firstMs == 0 && t.fork.cadence.firstMs == 4000 && t.ward.cadence.firstMs == 10000);
        CHECK(t.rending.cadence.firstMs == 16000 && t.volley.cadence.firstMs == 17000);
        CHECK(t.fork.cadence.firstMs + t.fork.cadence.everyMs == 14000);
    }

    void TestRules()
    {
        CHECK(RendingStacksAfter(0, 5) == 1 && RendingStacksAfter(4, 5) == 5 && RendingStacksAfter(5, 5) == 5);
        CHECK(RendingStacksAfter(11, 0) == 12 && RendingStacksAfter(255, 0) == 255);
        CHECK(Near(RendingTickPct(5, 0.5f), 2.5f) && Near(RendingTickPct(11, 1.f), 11.f));

        // Forked Lightning forks transitively within 8 yd, the z band holds, the first is first
        std::vector<ForkPoint> const pts{ { { 0.f, 0.f }, 0.f }, { { 7.f, 0.f }, 0.f }, { { 14.f, 0.f }, 0.f },
            { { 30.f, 0.f }, 0.f }, { { 0.f, 8.f }, 0.f }, { { 0.f, 4.f }, 9.f } };
        std::vector<std::size_t> chain = ForkChain(pts, 0, 8.f, 6.f);
        CHECK(chain.size() == 4);
        if (chain.size() == 4)
            CHECK(chain[0] == 0 && chain[1] == 1 && chain[2] == 4 && chain[3] == 2);         // breadth first
        chain = ForkChain(pts, 3, 8.f, 6.f);
        CHECK(chain.size() == 1 && chain[0] == 3);                                          // spread: one player
        CHECK(ForkChain(pts, 9, 8.f, 6.f).empty());

        CHECK(ShieldWallScaled(1000, true, 75.f) == 250);
        CHECK(ShieldWallScaled(1000, false, 75.f) == 1000);
        CHECK(ShieldWallScaled(1001, true, 75.f) == 250);                                   // rounded
        CHECK(ShieldWallScaled(1000, true, 100.f) == 0 && ShieldWallScaled(1000, true, 0.f) == 1000);

        CHECK(WardHealAmount(38000, 3.f) == 1140);
        CHECK(WardHealAmount(610000, 1.f) == 6100);
        CHECK(WardHealAmount(10, 1.f) == 1 && WardHealAmount(0, 3.f) == 0 && WardHealAmount(1000, 0.f) == 0);

        CHECK(MsToCycleOffset(0, 4000, 20000) == 4000);
        CHECK(MsToCycleOffset(5000, 4000, 20000) == 19000);
        CHECK(MsToCycleOffset(17000, 17000, 20000) == 0);
        CHECK(MsToCycleOffset(25000, 0, 20000) == 15000);
        CHECK(MsToCycleOffset(1234, 5, 0) == 0);
    }

    void TestClock()
    {
        PowerClock c;
        CHECK(!c.Armed() && !c.Due(0));
        c.Arm(1000, { 4000, 6000 });
        CHECK(!c.Due(4999) && c.Due(5000));
        c.Fired(5100);
        CHECK(c.Next() == 11100 && !c.Due(11099) && c.Due(11100));
        c.Delay(11100, 1000);                       // a busy caster: try again in 1 s
        CHECK(!c.Due(12099) && c.Due(12100));
        PowerClock once;
        once.Arm(0, { 500, 0 });
        CHECK(once.Due(500));
        once.Fired(500);
        CHECK(!once.Armed() && !once.Due(100000));
    }

    void TestEngineSource()
    {
        std::filesystem::path const dir = std::filesystem::path(__FILE__).parent_path().parent_path() / "src"
            / "SunkenTemple";
        std::string const cpp = ReadFile(dir / "SunkenTempleKit.cpp");
        std::string const h = ReadFile(dir / "SunkenTempleKit.h");
        CHECK(!cpp.empty() && !h.empty());
        // rule 2: the avoidable-or-not hits are flat registry hits; Forked Lightning and the Volley take no Weakened
        CHECK(Count(cpp, "DungeonKit::RegistryHit(owner, hit, spec);") == 1);
        CHECK(Count(cpp, "return DungeonKit::RegistryHit(owner, targets, spec);") == 1);
        CHECK(Count(cpp, "spec.weakened = false;") == 2);
        // the bleed stacks from the owner with the cap (0: none)
        CHECK(Count(cpp, "return DungeonKit::AddStacks(victim, values.bleedSpell, 1, owner, cap);") == 1);
        // the bars: Frailty never kickable (the dispel), the Volley kickable (the kick)
        CHECK(Count(cpp, ".name = \"frailty\", .kickable = false") == 1);
        CHECK(Count(cpp, ".name = \"volley\", .kickable = true") == 1);
        // the bots: a dispel, a kick, a kill target, the Shield Wall front judge (Mol'dar's Door) and the fork Spread
        CHECK(Count(cpp, "d.dispels.push_back(BossMechanics::DispelEntry(kit.frailty.debuffSpell,") == 1);
        CHECK(Count(cpp, "d.interrupts.push_back(BossMechanics::InterruptEntry(casterEntry, kit.volley.castSpell,")
            == 1);
        CHECK(Count(cpp, "d.targets.push_back(BossMechanics::TargetEntry(kit.ward.wardEntry, kit.ward.targetPriority,")
            == 1);
        CHECK(Count(cpp, "BossMechanics::TankExempt::Yes);") == 1);
        CHECK(Count(cpp, "ref.FollowFacing().Persistent(") == 1);
        CHECK(Count(cpp, "MechanicRef ref = Mechanic::Spread(owner, values.forkYd, Milliseconds(0));") == 1);
        // the ward: passive, rooted, its health; ticks only while it lives
        CHECK(Count(cpp, "ward->SetReactState(REACT_PASSIVE);") == 1);
        CHECK(Count(cpp, "ward->SetControlled(true, UNIT_STATE_ROOT);") == 1);
        CHECK(Count(cpp, "it = _wards.erase(it);      // killed, or its life ran out") == 1);
        // rule 148: the driver's registry hits go through the boss's scale (Fury)
        CHECK(Count(cpp, "fork.pct = _scale(fork.pct);") == 1 && Count(cpp, "volley.pct = _scale(volley.pct);") == 1);
        // rule 6: every end path in Stop (bar, shapes, wards, bleeds, Frailty, look); rule 156: the summary line
        std::size_t const stop = cpp.find("void DefenderPowers::Stop(Creature* owner, char const* why)");
        CHECK(stop != std::string::npos);
        for (char const* step : { "_bars.Cancel(owner);", "Mechanic::Cancel(owner, _spread);",
            "LowerShieldWall(owner, _judge, _kit.wall);", "ward->DespawnOrUnsummon();",
            "ClearRending(owner, _kit.rending);", "ClearFrailty(owner, _kit.frailty);",
            "Log(\"powers-summary\"" })
            CHECK(cpp.find(step, stop) != std::string::npos);
        // the header names the six signatures as (owner, values)
        for (char const* sig : { "uint32 RendingStrike(Creature* owner, RendingValues const& values",
            "uint32 Frailty(Creature* owner, FrailtyValues const& values);",
            "GuidSet ForkedLightning(Creature* owner, ForkValues const& values",
            "void ShieldWallDamage(Creature* owner, Unit* attacker, uint32& damage, ShieldWallValues const& values);",
            "BossMechanics::MechanicHandle Volley(Creature* owner, VolleyValues const& values);",
            "Creature* HealingWard(Creature* owner, WardValues const& values);" })
            CHECK(Count(h, sig) == 1);
    }

    // F-1a (R-1 queue for D7H and D8): rule 12 bounds on the held shapes, the descriptor-owner option, and D8's kept
    // stock kits as one shared driver.
    void TestF1aKitItems()
    {
        std::filesystem::path const dir = std::filesystem::path(__FILE__).parent_path().parent_path() / "src"
            / "SunkenTemple";
        std::string const cpp = ReadFile(dir / "SunkenTempleKit.cpp");
        std::string const h = ReadFile(dir / "SunkenTempleKit.h");
        // rule 12: the fork Spread and the Shield Wall judge keep the caller's floor (DefenderPowers::SetBounds)
        CHECK(Count(cpp, "ref.Within(*bounds);") == 2);
        CHECK(Count(cpp, "_judge = RaiseShieldWall(owner, _kit.wall, bounds);") == 1);
        CHECK(Count(cpp, "_spread = RaiseForkSpread(owner, _kit.fork, bounds);") == 1);
        CHECK(Count(h, "void SetBounds(BossMechanics::SpotBounds bounds)") == 1);
        // Arm keeps the bounds (set before Arm), forgets the mirror; Take edits the mirror's descriptor too
        std::size_t const arm = cpp.find("void DefenderPowers::Arm(");
        std::size_t const take = cpp.find("bool DefenderPowers::Take(");
        CHECK(arm != std::string::npos && take != std::string::npos);
        CHECK(cpp.find("_bounds", arm) > take);
        CHECK(cpp.find("_mirror.Clear();", arm) < take);
        CHECK(cpp.find("Mechanic::EditDescriptor(mirror, describe);", take) != std::string::npos);
        // RF-1A MJ-1: Take edits a live mirror only and forgets a dead one (never a new encounter on a corpse);
        // MirrorDescriptorTo never takes a dead unit.
        {
            std::size_t const live = cpp.find("if (mirror && mirror->IsAlive())", take);
            std::size_t const edit = cpp.find("Mechanic::EditDescriptor(mirror, describe);", take);
            CHECK(live != std::string::npos && live < edit);
            CHECK(cpp.find("_mirror.Clear();", edit) < cpp.find("Log(\"power-taken\"", take));
            std::size_t const to = cpp.find("void DefenderPowers::MirrorDescriptorTo(");
            CHECK(cpp.find("mirror == owner || !mirror->IsAlive())", to) != std::string::npos);
        }
        CHECK(Count(h, "void MirrorDescriptorTo(Creature* owner, Creature* mirror);") == 1);
        std::size_t const stop = cpp.find("void DefenderPowers::Stop(Creature* owner, char const* why)");
        CHECK(cpp.find("_mirror.Clear();", stop) != std::string::npos);

        // the hoisted kits: every kit of D8 and the end path
        std::string const ecpp = ReadFile(dir / "SunkenTempleKitDefenderExtras.cpp");
        std::string const eh = ReadFile(dir / "SunkenTempleKitDefenderExtras.h");
        CHECK(!ecpp.empty() && !eh.empty());
        for (char const* kit : { "void DefenderExtras::Cleave(", "void DefenderExtras::Totem(",
            "void DefenderExtras::RaiseSkeleton(", "bool DefenderExtras::ShieldSlam(",
            "void DefenderExtras::SummonGuardians(", "void DefenderExtras::StartBolt(",
            "void DefenderExtras::StartWave(",
            "void DefenderExtras::Renew(", "void DefenderExtras::OnBarEnded(" })
            CHECK(Count(ecpp, kit) == 1);
        CHECK(Count(ecpp, ".Within(_bounds).Tag(D::TAG_CLEAVE);") == 1);      // rule 12 on the Cleave
        CHECK(Count(ecpp, "SendAtTank(owner, ") == 2);                        // rule 19: skeletons and Guardians
        CHECK(Count(ecpp, "D::MayRaise(it->second, alive)") == 1);            // the skeleton ceiling
        CHECK(Count(ecpp, ".name = \"shadow-bolt\", .kickable = true") == 1);
        CHECK(Count(ecpp, ".name = \"healing-wave\", .kickable = true") == 1);
        std::size_t const estop = ecpp.find("void DefenderExtras::Stop(Creature* owner)");
        CHECK(estop != std::string::npos);
        for (char const* step : { "Mechanic::Cancel(owner, h);", "_bars.Cancel(owner);", "_bars.Reset();",
            "_totems.clear();", "_skeletons.clear();" })
            CHECK(ecpp.find(step, estop) != std::string::npos);
        // the Arm order: the hooks (the latch's key lives there) before the latch is re-made
        std::size_t const earm = ecpp.find("void DefenderExtras::Arm(");
        CHECK(ecpp.find("_hooks = std::move(hooks);", earm) < ecpp.find("_bars = DungeonKit::BarLatch(", earm));

        // R-1 GA-M4: the shared kit's LingerSpec carries optional bounds (unset: no change for other dungeons)
        std::string const kitH = ReadFile(dir.parent_path() / "Kit" / "DungeonKit.h");
        std::string const kitCpp = ReadFile(dir.parent_path() / "Kit" / "DungeonKit.cpp");
        CHECK(Count(kitH, "std::optional<BossMechanics::SpotBounds> bounds;") == 1);
        CHECK(Count(kitCpp, "if (linger.bounds)\n            ref.Within(*linger.bounds);") == 1);
    }
}

int main()
{
    TestPowers();
    TestPresets();
    TestRules();
    TestClock();
    TestEngineSource();
    TestF1aKitItems();
    return Report("sunk_kit_test");
}
