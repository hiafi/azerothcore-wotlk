/*
 * mod-dungeon-bosses, Zul'Gurub D5H: High Priestess Arlokk's hard mode, Bethekk (heroic only; SPEC docs/dungeons/
 * zul-gurub-rework.md "## High Priestess Arlokk", "### Hard mode", AR6, AR12-AR18, rulings 104, 106-108; HANDOFF
 * section 3.7.5, rule 32). It fights on D5's AI (boss_arlokk_rework) through ArlokkFight.h and never edits it. Every
 * number is ArlokkHardModeLogic.h's.
 *
 *   The trigger      S0's: one player's offering at the altar of Bethekk (heroic only, never a bot), latched by the
 *                    instance at the pull (the frame's HardMode()), the loot bit at the pull, the kill slot at the
 *                    kill. D5 asks the factory registered here for one Bethekk per hard mode pull: the heroic at
 *                    300,000 per player, the hard enrage at 8:00 (EnrageMs), the burst at 50% (BurstPct). One INFO
 *                    line on arming.
 *   Phase 1          ruling 106: the endless pack (OwnsPack: D5 counts no cycle pack): 1 Zulian Prowler per 10 every
 *                    10 s for the whole phase, the hunt included, one at a time, never fewer in a cycle than the
 *                    heroic's pack of that cycle, at most 30 alive; the screen holds the Mark through the hunt and its
 *                    holders do not search (ScreenThroughHunt); every prowler that dies deals 5% to everyone fighting
 *   Phase 2          ruling 104: her first lethal hit is clamped (LethalGuard) and, on the next update, Bethekk takes
 *                    the body: D5's kit suspended, the hunt ended, the pack gone without a burst, the clones gone, the
 *                    panther x3 with the red ghost aura at 180,000 per player on a full bar, tanked. The second death
 *                    is the kill (D5's frame: loot, kill slot, lockout)
 *   AR13 the Gaze    a 0-100 bar on her power field (KT-R PowerMeter; her aura's stack count mirrors it): each beat
 *                    +1 a Mark in the open, +0.25 a Mark inside a Shroud; the emote at 75
 *   AR14 the Marks   1 per 7 (3 at 20), never her tank, red, blue and green, passed to new players every 30 s
 *   AR15 the Feast   at 100 she leaps to a Mark (one in the open first) and kills them; the bar resets; Fed +25%
 *                    damage done a stack for the rest of the fight; the dead Mark's Mark passes at once
 *   AR16 Shroud      every 15 s a random unmarked player (not her tank) carries it 2 s (the bots' Bait: a spot 15 yd
 *                    from her, off the live clouds), then a 10 yd cloud for 20 s: 6% Shadow a second to everyone inside
 *                    (the registry for the unmarked, a lasting Zone the bots keep out of; this file for the Marks, for
 *                    whom the newest cloud is a lasting Stack point)
 *   AR17 Rend Flesh  a stack on her tank every 5 s (2% a second a stack, 10 s); the bots swap at 3
 *
 * `.dbtest zg arlokkhm <subcommand>` fires one mechanic now (the table at the end). Every firing logs one INFO line
 * "zg arlokk hm-<mechanic> ..." with her health percent (rule 40). Nothing is mirrored from another core or a stock
 * script.
 */

#include "ArlokkFight.h"
#include "ArlokkHardModeLogic.h"
#include "ArlokkLogic.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "ChatCommand.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitRaid.h"
#include "DungeonKitRaidCount.h"
#include "DungeonKitRaidLogic.h"
#include "DungeonKitRaidUnits.h"
#include "InstanceScript.h"
#include "Map.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "Random.h"
#include "SpellAuras.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include "ThreatManager.h"
#include "ZulGurubKit.h"
#include "ZulGurubRework.h"
#include "ZulGurubTestCommand.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

using namespace Acore::ChatCommands;
using namespace ZulGurubRework;
using namespace ZgArlokkHardMode;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;
using ZgArlokk::ArlokkFight;
using ZgArlokk::ArlokkHardMode;

static_assert(Tune::kHealthPerPlayer >= ZgArlokk::Tune::kHeroicHealthPerPlayer, "hard mode at least heroic");
static_assert(Tune::kBurstPct >= ZgArlokk::Tune::kBurstPct, "the burst at least the heroic's");
static_assert(Tune::kAliveCap == ZgArlokk::Tune::kPackCap, "the endless pack keeps D5's cap");
static_assert(Tune::kEnrageMs > ZgArlokk::Tune::kEnrageMs, "the hard mode adds phase 2 to the fight's length");
static_assert(kFirstText > ZgArlokk::kLastText, "D5H's texts follow D5's");

namespace
{
    uint32 constexpr kNever = std::numeric_limits<uint32>::max();
    uint32 constexpr kRetryMs = 1000;
    uint8 constexpr kSchoolShadow = 5;

    Milliseconds Ms(uint32 ms)
    {
        return Milliseconds(ms);
    }

    std::string Until(uint32 at, uint32 now)
    {
        if (at == kNever)
            return "-";
        return at > now ? std::to_string((at - now) / 1000) + "s" : std::string("now");
    }

    Spot SpotOf(Position const& p)
    {
        return Spot{ p.GetPositionX(), p.GetPositionY() };
    }

    // Everyone who is not a Mark of Bethekk (players only): the Shroud's Zone and the bait's carry.
    BossMechanics::Eligibility Unmarked()
    {
        BossMechanics::Eligibility e;
        e.excludeAuras.assign(kMarkSpells.begin(), kMarkSpells.end());
        e.playersOnly = true;
        return e;
    }

    // A cloud on the plaza's floor.
    struct Shroud
    {
        Position at;
        uint32 until = 0;
        MechanicHandle zone;
        MechanicHandle cover;
        ObjectGuid helper;
    };

    // A Shroud on its carrier for the 2 s warning.
    struct Bait
    {
        ObjectGuid carrier;
        uint32 landAt = 0;
        Position last;
        std::optional<Spot> preferred;
        MechanicHandle carry;
    };

    struct Feast
    {
        ObjectGuid victim;
        uint32 killAt = 0;
    };
}

// ---- Bethekk: one per hard mode pull (ArlokkFight.h) ---------------------------------------------------------------

class arlokk_bethekk : public ArlokkHardMode
{
public:
    void OnEngage(ArlokkFight& fight) override
    {
        _lethal.Arm();
        uint32 const clamped = DungeonKit::RaidCount::Clamp(fight.Held());
        // Rule 32: the one line on arming (the pull line carries hardmode=1 too).
        fight.Log("hm-armed", Acore::StringFormat("bethekk health_per_player={} bethekk_per_player={} enrage={}s "
            "burst={:.0f}% pack_death={:.0f}% endless_gap={}ms per_cycle={} marks={} held={}", Tune::kHealthPerPlayer,
            Tune::kBethekkHealthPerPlayer, Tune::kEnrageMs / 1000, Tune::kBurstPct, Tune::kPackDeathPct,
            EndlessIntervalMs(clamped, 0), EndlessPerCycle(clamped, 0), MarkCount(clamped), fight.Held()));
    }

    // Ruling 106: phase 1's pack is this file's, the hunt included; phase 2 has none (D5's kit is suspended).
    bool OwnsPack(ArlokkFight const& /*fight*/) const override { return true; }
    // The endless pack in a hunt: the screen bots stay on the Mark, the rest search (SPEC "Bots").
    bool ScreenThroughHunt(ArlokkFight const& /*fight*/) const override { return true; }
    float BurstPct(ArlokkFight const& /*fight*/) const override { return Tune::kBurstPct; }
    uint32 EnrageMs(ArlokkFight const& /*fight*/) const override { return Tune::kEnrageMs; }

    void ConfigureDescriptor(ArlokkFight& /*fight*/, BossMechanics::Descriptor& d) override
    {
        // AR17: Rend Flesh swaps the tanks at 3 stacks (no stacks before phase 2).
        d.tauntSwaps.emplace_back(uint32(ZgArlokk::kEntry), uint32(SPELL_REND), uint8(Tune::kRendSwapStacks));
    }

    void OnCycleStart(ArlokkFight& fight, uint32 cycle) override
    {
        if (_phase != Phase::Arlokk)
            return;
        uint32 const now = fight.FightMs();
        uint32 const clamped = DungeonKit::RaidCount::Clamp(fight.Held());
        _gapMs = EndlessIntervalMs(clamped, cycle);
        if (_nextProwler == kNever)
            _nextProwler = now + Tune::kEndlessFirstMs;
        Log(fight, "hm-pack", Acore::StringFormat("cycle={} gap={}ms per_cycle={} heroic_would={} alive={}", cycle,
            _gapMs, EndlessPerCycle(clamped, cycle), ZgArlokk::PackCount(clamped, true, cycle),
            fight.Prowlers().size()));
    }

    // Phase 2's trigger: her first lethal hit, clamped here; the change runs from the update (never inside the damage
    // handler).
    void OnDamageTaken(ArlokkFight& fight, Unit* /*attacker*/, uint32& damage) override
    {
        if (_phase != Phase::Arlokk)
            return;
        _lethal.Intercept(fight.Arlokk(), damage, [this]() { _pendingBethekk = true; });
    }

    // AR12 HM: a dead prowler's 5% to everyone fighting (after D5's own burst).
    void OnProwlerDied(ArlokkFight& fight, Creature* /*prowler*/, Position const& /*at*/) override
    {
        Creature* me = fight.Arlokk();
        uint32 hit = 0;
        for (Player* p : fight.FightPlayers())
        {
            me->CastSpell(p, SPELL_PACK_DEATH, true);
            ++hit;
        }
        ++_packDeaths;
        Log(fight, "hm-pack-death", Acore::StringFormat("n={} hit={}", _packDeaths, hit));
    }

    void OnUpdate(ArlokkFight& fight, uint32 /*diff*/) override
    {
        uint32 const now = fight.FightMs();
        _now = now;
        if (_phase == Phase::Arlokk)
        {
            if (_pendingBethekk)
            {
                StartBethekk(fight, "death");
                return;
            }
            if (_nextProwler != kNever && now >= _nextProwler)
            {
                SpawnEndless(fight, "endless");
                _nextProwler += _gapMs;
                if (_nextProwler <= now)
                    _nextProwler = now + _gapMs;
            }
            return;
        }

        TrackBait(fight);
        if (_bait && now >= _bait->landAt)
            LandShroud(fight);
        if (_feast && now >= _feast->killAt)
            FinishFeast(fight);
        if (now >= _shroudAt)
            _shroudAt = StartBait(fight, nullptr, false) ? _shroudAt + Tune::kShroudEveryMs : now + kRetryMs;
        if (now >= _passAt)
        {
            PassMarks(fight, "pass");
            _passAt += Tune::kMarkPassMs;
        }
        if (now >= _rendAt)
        {
            Rend(fight, false);
            _rendAt += Tune::kRendEveryMs;
        }
        ExpireShrouds(fight, now);
    }

    void OnBeat(ArlokkFight& fight) override
    {
        if (_phase != Phase::Bethekk)
            return;
        _now = fight.FightMs();
        Reassert(fight);
        MarksInShrouds(fight);
        Gaze(fight);
    }

    void OnEnd(ArlokkFight& fight, bool died) override
    {
        Creature* me = fight.Arlokk();
        if (_bait && _bait->carry)
            Mechanic::Cancel(me, _bait->carry);
        for (Shroud const& s : _shrouds)
        {
            if (s.zone)
                Mechanic::Cancel(me, s.zone);
            if (s.cover)
                Mechanic::Cancel(me, s.cover);
            if (Creature* helper = me->GetMap()->GetCreature(s.helper))
                helper->DespawnOrUnsummon();
        }
        for (auto const& ref : me->GetMap()->GetPlayers())
            if (Player* p = ref.GetSource())
            {
                for (uint32 spell : kMarkSpells)
                    p->RemoveAurasDueToSpell(spell);
                p->RemoveAurasDueToSpell(SPELL_SHROUD_TELL);
                p->RemoveAurasDueToSpell(SPELL_REND);
            }
        _meter.End(me);
        me->RemoveAurasDueToSpell(SPELL_FED);
        me->RemoveAurasDueToSpell(SPELL_BETHEKK_LOOK);
        // Bethekk leaves the body: her corpse (or her reset) is the priestess again (phase 1's panther is D5's
        // transform aura, which D5 takes off itself).
        if (_phase == Phase::Bethekk)
            me->SetDisplayId(me->GetNativeDisplayId());
        fight.Log("hm-end", Acore::StringFormat("died={} phase={} bethekk_at={}s endless={} capped={} pack_deaths={} "
            "passes={} shrouds={} feasts={} fed={} gaze={} rends={} hp={:.1f}", died ? 1 : 0, PhaseName(_phase),
            _bethekkAt == kNever ? 0 : _bethekkAt / 1000, _endless, _capped, _packDeaths, _passes, _shroudCount,
            _feasts, _fed, _gaze.Value(), _rends, me->GetHealthPct()));
        _bait.reset();
        _shrouds.clear();
        _feast.reset();
        _marks.clear();
    }

    std::string StateLine() const override
    {
        std::string line = Acore::StringFormat("bethekk phase={} endless={} capped={} gap={}ms next_prowler={} "
            "pack_deaths={}", PhaseName(_phase), _endless, _capped, _gapMs, Until(_nextProwler, _now), _packDeaths);
        if (_phase == Phase::Bethekk)
            line += Acore::StringFormat(" | rose={}s marks={} gaze={} ({}q) feasts={} fed={} shrouds={} bait={} "
                "next shroud {} pass {} rend {} rends={}", _bethekkAt / 1000, _marks.size(), _gaze.Value(),
                _gaze.Quarters(), _feasts, _fed, _shrouds.size(), _bait ? 1 : 0, Until(_shroudAt, _now),
                Until(_passAt, _now), Until(_rendAt, _now), _rends);
        return line;
    }

    // ---- `.dbtest zg arlokkhm <mechanic>` (nullptr: fired; else why not) ----

    char const* Fire(ArlokkFight& fight, std::string_view what, Player* who)
    {
        _now = fight.FightMs();
        if (what == "bethekk")
        {
            if (_phase != Phase::Arlokk)
                return "Bethekk already rose";
            StartBethekk(fight, "test");
            return nullptr;
        }
        if (what == "prowler")
        {
            if (_phase != Phase::Arlokk)
                return "phase 1 only";
            return SpawnEndless(fight, "test") ? nullptr : "refused (on the cap)";
        }
        if (_phase != Phase::Bethekk)
            return "phase 2 only (`fire bethekk` first)";
        if (what == "shroud")
            return StartBait(fight, who, true) ? nullptr : "refused (a bait in flight, or nobody unmarked)";
        if (what == "pass")
        {
            PassMarks(fight, "test");
            return nullptr;
        }
        if (what == "feast")
        {
            if (_feast)
                return "a Feast is in flight";
            return StartFeast(fight, true) ? nullptr : "refused (no living Mark)";
        }
        if (what == "rend")
            return Rend(fight, true) ? nullptr : "refused (no tank)";
        return "unknown (bethekk, prowler, shroud, pass, feast, rend)";
    }

    char const* SetGaze(ArlokkFight& fight, uint32 points)
    {
        if (_phase != Phase::Bethekk)
            return "phase 2 only (`fire bethekk` first)";
        _gaze.Set(points);
        _meter.Set(fight.Arlokk(), _gaze.Value());
        Log(fight, "hm-gaze", Acore::StringFormat("test value={}", _gaze.Value()));
        return nullptr;
    }

private:
    // ---- lines ----

    void Log(ArlokkFight& fight, char const* mechanic, std::string const& detail) const
    {
        Creature* me = fight.Arlokk();
        fight.Log(mechanic, Acore::StringFormat("{} hp={:.1f}", detail, me ? me->GetHealthPct() : 0.f));
    }

    // ---- phase 1: the endless pack ----

    bool SpawnEndless(ArlokkFight& fight, char const* why)
    {
        std::size_t const alive = fight.Prowlers().size();
        if (alive >= Tune::kAliveCap)
        {
            if (!(_capped++ % 10))
                Log(fight, "hm-pack", Acore::StringFormat("capped alive={} n={}", alive, _capped));
            return false;
        }
        if (!fight.SpawnProwler(why))
            return false;
        ++_endless;
        return true;
    }

    // ---- phase 2: Bethekk rises ----

    void StartBethekk(ArlokkFight& fight, char const* why)
    {
        Creature* me = fight.Arlokk();
        uint32 const now = fight.FightMs();
        _phase = Phase::Bethekk;
        _pendingBethekk = false;
        _bethekkAt = now;
        _lethal.Disarm();                       // the second death is the kill

        fight.Say(ZgArlokk::TEXT_DEATH);
        fight.SuspendKit(true, "bethekk");
        fight.EndHunt("bethekk");
        uint32 const gone = fight.DespawnPack(false, "bethekk");
        fight.ClearMarks("bethekk");
        _nextProwler = kNever;

        me->InterruptNonMeleeSpells(false);
        me->RemoveAurasDueToSpell(ZgArlokk::SPELL_PANTHER_FORM);
        // Bethekk's bar: 180,000 per player at the held count, at the pull's test scale, full.
        DungeonKit::RaidBossAI const* frame = DungeonKit::RaidAIOf(me);
        uint32 const scale = frame ? frame->HealthScalePct() : 100;
        uint32 const perPlayer = DungeonKit::Raid::ScaledPerPlayer(Tune::kBethekkHealthPerPlayer, scale);
        uint32 const max = DungeonKit::RaidCount::ApplyHealth(me,
            DungeonKit::RaidCount::HealthFor(fight.Held(), perPlayer));
        me->SetFullHealth();
        me->SetDisplayId(kDisplayBethekk, kBethekkScale);
        SetDaggers(me, false);
        me->CastSpell(me, SPELL_BETHEKK_LOOK, true);
        fight.Say(TEXT_BETHEKK_RISES);

        DungeonKit::MeterSpec meter;
        meter.power = POWER_ENERGY;
        meter.max = Tune::kGazeMax;
        meter.wrap = false;
        meter.mirrorAura = SPELL_GAZE_MIRROR;
        _meter.Begin(me, meter);
        _gaze.Reset();
        fight.RefreshDescriptor();

        PassMarks(fight, "rise");
        _passAt = now + Tune::kMarkPassMs;
        _shroudAt = now;
        _rendAt = now + Tune::kRendEveryMs;
        Log(fight, "hm-bethekk", Acore::StringFormat("rise why={} at={}s health={} per_player={} scale={} "
            "prowlers_gone={} marks={}", why, now / 1000, max, perPlayer, scale, gone, _marks.size()));
    }

    // Each beat: the look, the bar and Fed written again (rule 31), every living Mark wearing its color.
    void Reassert(ArlokkFight& fight)
    {
        Creature* me = fight.Arlokk();
        if (me->GetDisplayId() != kDisplayBethekk)
            me->SetDisplayId(kDisplayBethekk, kBethekkScale);
        if (me->GetUInt32Value(UNIT_VIRTUAL_ITEM_SLOT_ID + 0) || me->GetUInt32Value(UNIT_VIRTUAL_ITEM_SLOT_ID + 1))
            SetDaggers(me, false);
        if (!me->HasAura(SPELL_BETHEKK_LOOK))
            me->CastSpell(me, SPELL_BETHEKK_LOOK, true);
        _meter.Reassert(me);
        uint32 const fed = DungeonKit::Stacks(me, SPELL_FED);
        if (fed != _fed)
            DungeonKit::AddStacks(me, SPELL_FED, int32(_fed) - int32(fed), me, Tune::kFedCap);
        for (std::size_t i = 0; i < _marks.size(); ++i)
            if (Player* p = MarkUnit(fight, i))
                if (!p->HasAura(kMarkSpells[i % kMarkSpells.size()]))
                    me->AddAura(kMarkSpells[i % kMarkSpells.size()], p);
    }

    // Her tank: her victim, else (just out of a hunt, before she has turned on anyone) the top of her threat list.
    static Unit* Tank(Creature* me)
    {
        if (Unit* victim = me->GetVictim())
            return victim;
        return me->GetThreatMgr().GetCurrentVictim();
    }

    static void SetDaggers(Creature* me, bool on)
    {
        me->SetUInt32Value(UNIT_VIRTUAL_ITEM_SLOT_ID + 0, on ? ZgArlokk::kStockDagger : 0);
        me->SetUInt32Value(UNIT_VIRTUAL_ITEM_SLOT_ID + 1, on ? ZgArlokk::kStockDagger : 0);
    }

    // ---- AR14 the Marks ----

    Player* MarkUnit(ArlokkFight& fight, std::size_t i) const
    {
        if (i >= _marks.size())
            return nullptr;
        Creature* me = fight.Arlokk();
        Player* p = ObjectAccessor::GetPlayer(*me, _marks[i]);
        return p && p->IsAlive() && p->IsInMap(me) ? p : nullptr;
    }

    bool IsMark(ObjectGuid guid) const
    {
        return std::find(_marks.begin(), _marks.end(), guid) != _marks.end();
    }

    void Unmark(Creature* me, ObjectGuid guid) const
    {
        if (Player* p = ObjectAccessor::GetPlayer(*me, guid))
            for (uint32 spell : kMarkSpells)
                p->RemoveAurasDueToSpell(spell);
    }

    // The players who may take a Mark now: fighting, never her tank, never in `skip`.
    std::vector<Player*> MarkPool(ArlokkFight& fight, std::vector<ObjectGuid> const& skip) const
    {
        Unit const* tank = Tank(fight.Arlokk());
        std::vector<Player*> pool;
        for (Player* p : fight.FightPlayers())
            if (p != tank && std::find(skip.begin(), skip.end(), p->GetGUID()) == skip.end())
                pool.push_back(p);
        return pool;
    }

    // Every 30 s (and as Bethekk rises) the Marks go to new players: 1 per 7, never her tank.
    void PassMarks(ArlokkFight& fight, char const* why)
    {
        Creature* me = fight.Arlokk();
        std::vector<ObjectGuid> const old = _marks;
        for (ObjectGuid const& guid : old)
            Unmark(me, guid);
        _marks.clear();
        std::vector<Player*> const pool = MarkPool(fight, {});
        std::vector<MarkCandidate> candidates;
        for (Player* p : pool)
            candidates.push_back({ p->HasTankSpec(), std::find(old.begin(), old.end(), p->GetGUID()) != old.end() });
        uint32 const n = MarkCount(DungeonKit::RaidCount::Clamp(fight.Held()));
        auto rand = [](uint32 k) { return k ? urand(0, k - 1) : 0u; };
        std::string names;
        for (std::size_t idx : PickMarks(candidates, n, rand))
        {
            Player* p = pool[idx];
            me->AddAura(kMarkSpells[_marks.size() % kMarkSpells.size()], p);
            _marks.push_back(p->GetGUID());
            names += (names.empty() ? "" : ",") + p->GetName();
        }
        ++_passes;
        if (!_marks.empty())
            fight.Say(TEXT_MARKS_PASS);
        RefreshCover(fight);
        Log(fight, "hm-marks", Acore::StringFormat("why={} n={} of={} pool={} marks=[{}] pass={}", why, _marks.size(),
            n, pool.size(), names, _passes));
    }

    // The Feast's victim: their Mark goes to a new player at once (designer question 4), the color kept.
    void ReplaceMark(ArlokkFight& fight, ObjectGuid victim)
    {
        Creature* me = fight.Arlokk();
        auto it = std::find(_marks.begin(), _marks.end(), victim);
        if (it == _marks.end())
            return;
        std::size_t const slot = std::size_t(it - _marks.begin());
        Unmark(me, victim);
        std::vector<ObjectGuid> skip = _marks;
        std::vector<Player*> const pool = MarkPool(fight, skip);
        std::vector<MarkCandidate> candidates;
        for (Player* p : pool)
            candidates.push_back({ p->HasTankSpec(), false });
        auto rand = [](uint32 k) { return k ? urand(0, k - 1) : 0u; };
        std::vector<std::size_t> const pick = PickMarks(candidates, 1, rand);
        if (pick.empty())
        {
            _marks.erase(it);
            Log(fight, "hm-marks", "replace none");
        }
        else
        {
            Player* p = pool[pick.front()];
            *it = p->GetGUID();
            me->AddAura(kMarkSpells[slot % kMarkSpells.size()], p);
            Log(fight, "hm-marks", Acore::StringFormat("replace slot={} by={}", slot, p->GetName()));
        }
        RefreshCover(fight);
    }

    // ---- AR13 the Gaze, AR15 the Feast ----

    bool InShroud(Player const* p) const
    {
        for (Shroud const& s : _shrouds)
            if (p->GetExactDist2d(s.at.GetPositionX(), s.at.GetPositionY()) <= Tune::kShroudRadiusYd
                && std::fabs(p->GetPositionZ() - s.at.GetPositionZ()) <= Tune::kZToleranceYd)
                return true;
        return false;
    }

    void Gaze(ArlokkFight& fight)
    {
        Creature* me = fight.Arlokk();
        uint32 open = 0;
        uint32 hidden = 0;
        for (std::size_t i = 0; i < _marks.size(); ++i)
            if (Player* p = MarkUnit(fight, i))
                ++(InShroud(p) ? hidden : open);
        uint32 const before = _gaze.Value();
        GazeStep const step = _gaze.Beat(open, hidden);
        _meter.Set(me, step.value);
        if (step.warned)
        {
            fight.Say(TEXT_GAZE_NARROWS);
            Log(fight, "hm-gaze", Acore::StringFormat("warn value={} open={} hidden={}", step.value, open, hidden));
        }
        // One line every 25 points (SIM and the clears read the rate).
        if (step.value / 25 != before / 25)
            Log(fight, "hm-gaze", Acore::StringFormat("value={} open={} hidden={}", step.value, open, hidden));
        if (step.full && !_feast)
            StartFeast(fight, false);
    }

    // She leaps to a Mark (one in the open first) and kills them 0.5 s later.
    bool StartFeast(ArlokkFight& fight, bool test)
    {
        Creature* me = fight.Arlokk();
        std::vector<MarkView> views;
        for (std::size_t i = 0; i < _marks.size(); ++i)
        {
            Player* p = MarkUnit(fight, i);
            views.push_back({ p != nullptr, p && InShroud(p) });
        }
        auto rand = [](uint32 k) { return k ? urand(0, k - 1) : 0u; };
        std::optional<std::size_t> const pick = PickFeast(views, rand);
        if (!pick)
            return false;     // the bar waits at 100 for a living Mark
        Player* victim = MarkUnit(fight, *pick);
        _feast = Feast{ victim->GetGUID(), fight.FightMs() + Tune::kFeastLeapMs };
        fight.Say(TEXT_FEAST, victim);
        me->CastSpell(me, ZgArlokk::SPELL_LEAP_LOOK, true);
        float const dist = me->GetExactDist2d(victim);
        if (dist >= 1.f)
            me->GetMotionMaster()->MoveJump(victim->GetPositionX(), victim->GetPositionY(), victim->GetPositionZ(),
                std::max(ZgArlokk::Tune::kJumpSpeedXY, dist * 1000.f / float(Tune::kFeastLeapMs)),
                ZgArlokk::Tune::kJumpSpeedZ);
        Log(fight, "hm-feast", Acore::StringFormat("leap victim={} hidden={} dist={:.1f}{}", victim->GetName(),
            views[*pick].hidden ? 1 : 0, dist, test ? " test=1" : ""));
        return true;
    }

    void FinishFeast(ArlokkFight& fight)
    {
        Creature* me = fight.Arlokk();
        Feast const feast = *_feast;
        _feast.reset();
        Player* victim = ObjectAccessor::GetPlayer(*me, feast.victim);
        bool const struck = victim && victim->IsAlive() && victim->IsInMap(me);
        if (struck)
            me->CastSpell(victim, SPELL_FEAST, true);
        ++_feasts;
        _fed = std::min(_fed + 1, Tune::kFedCap);
        DungeonKit::AddStacks(me, SPELL_FED, 1, me, Tune::kFedCap);
        _gaze.Reset();
        _meter.Set(me, 0);
        Log(fight, "hm-feast", Acore::StringFormat("kill victim={} struck={} fed={} ({:.0f}%) n={}",
            victim ? victim->GetName() : feast.victim.ToString(), struck ? 1 : 0, _fed, Tune::kFedPct * float(_fed),
            _feasts));
        ReplaceMark(fight, feast.victim);
    }

    // ---- AR16 the Shroud ----

    std::vector<Spot> LiveCenters() const
    {
        std::vector<Spot> out;
        for (Shroud const& s : _shrouds)
            out.push_back(SpotOf(s.at));
        return out;
    }

    // A random unmarked fighting player (not her tank) carries the next cloud for 2 s; `who` when given and fit.
    bool StartBait(ArlokkFight& fight, Player* who, bool test)
    {
        if (_bait)
            return false;
        Creature* me = fight.Arlokk();
        Unit const* tank = Tank(me);
        std::vector<Player*> pool;
        for (Player* p : fight.FightPlayers())
            if (p != tank && !IsMark(p->GetGUID()))
                pool.push_back(p);
        Player* carrier = nullptr;
        if (who && std::find(pool.begin(), pool.end(), who) != pool.end())
            carrier = who;
        else if (!pool.empty())
            carrier = pool[urand(0, uint32(pool.size() - 1))];
        if (!carrier)
            return false;

        Bait bait;
        bait.carrier = carrier->GetGUID();
        bait.landAt = fight.FightMs() + Tune::kShroudWarnMs;
        bait.last = carrier->GetPosition();
        bait.preferred = ShroudSpot(SpotOf(me->GetPosition()), SpotOf(carrier->GetPosition()), LiveCenters());
        me->AddAura(SPELL_SHROUD_TELL, carrier);
        MechanicRef ref = Mechanic::Circle(me, carrier, Tune::kShroudRadiusYd, Ms(Tune::kShroudWarnMs));
        if (ref.IsValid())
        {
            BossMechanics::DropSpotRule drop;
            drop.Within(fight.PlazaBounds());
            if (bait.preferred)
                drop.Prefer(Position(bait.preferred->x, bait.preferred->y, ZgArlokk::kFloorZ), Tune::kShroudPreferYd);
            ref.AnchorOn(carrier).Eligible(Unmarked()).DropSpot(drop).Within(fight.PlazaBounds())
                .ZTolerance(Tune::kZToleranceYd).Color(BossMechanics::Color::Black).Tag(TAG_SHROUD_BAIT);
            bait.carry = ref.Handle();
            fight.Track(bait.carry);
        }
        _bait = bait;
        Log(fight, "hm-shroud", Acore::StringFormat("bait carrier={} pool={} spot={}{}", carrier->GetName(),
            pool.size(), bait.preferred ? Acore::StringFormat("({:.1f}, {:.1f})", bait.preferred->x,
            bait.preferred->y) : std::string("none"), test ? " test=1" : ""));
        return true;
    }

    // The carrier's last spot on the plaza's floor (where the cloud lands if they die or step off it).
    void TrackBait(ArlokkFight& fight)
    {
        if (!_bait)
            return;
        Creature* me = fight.Arlokk();
        Player* p = ObjectAccessor::GetPlayer(*me, _bait->carrier);
        if (p && p->IsAlive() && p->IsInMap(me) && OnFloor(me, p->GetPositionX(), p->GetPositionY())
            && ZgArlokk::InPlaza(p->GetPositionX(), p->GetPositionY(), p->GetPositionZ()))
            _bait->last = p->GetPosition();
    }

    void LandShroud(ArlokkFight& fight)
    {
        Creature* me = fight.Arlokk();
        uint32 const now = fight.FightMs();
        Bait const bait = *_bait;
        _bait.reset();
        if (Player* p = ObjectAccessor::GetPlayer(*me, bait.carrier))
            p->RemoveAurasDueToSpell(SPELL_SHROUD_TELL);
        Position at = bait.last;
        if (!OnFloor(me, at.GetPositionX(), at.GetPositionY()))
        {
            if (!bait.preferred)
            {
                Log(fight, "hm-shroud", "land skipped=off-floor");
                return;
            }
            at.Relocate(bait.preferred->x, bait.preferred->y, FloorZ(me, bait.preferred->x, bait.preferred->y));
        }

        Shroud shroud;
        shroud.at = at;
        shroud.until = now + Tune::kShroudMs;
        if (Creature* helper = me->SummonCreature(NPC_SHROUD, at, TEMPSUMMON_TIMED_DESPAWN, Tune::kShroudMs + 1000))
        {
            helper->CastSpell(helper, SPELL_SHROUD_LOOK, true);
            shroud.helper = helper->GetGUID();
            fight.TrackSummon(helper);
        }
        // Everyone not marked: a lasting Zone, 6% Shadow at every 1 s tick (the tank row on a tank).
        MechanicRef zone = Mechanic::Circle(me, BossMechanics::Anchor(at), Tune::kShroudRadiusYd, Ms(0));
        if (zone.IsValid())
        {
            zone.Persistent(Ms(Tune::kShroudMs), Ms(Tune::kShroudTickMs)).Damage(Tune::kShroudPct)
                .TankDamage(Tune::kShroudPct).School(kSchoolShadow).Spell(SPELL_SHROUD_HIT).Eligible(Unmarked())
                .Within(fight.PlazaBounds()).ZTolerance(Tune::kZToleranceYd).Color(BossMechanics::Color::Black)
                .Tag(TAG_SHROUD);
            shroud.zone = zone.Handle();
            fight.Track(shroud.zone);
        }
        _shrouds.push_back(shroud);
        ++_shroudCount;
        RefreshCover(fight);
        float const fromBoss = me->GetExactDist2d(at.GetPositionX(), at.GetPositionY());
        Log(fight, "hm-shroud", Acore::StringFormat("land n={} at=({:.1f}, {:.1f}) boss_yd={:.1f} live={}",
            _shroudCount, at.GetPositionX(), at.GetPositionY(), fromBoss, _shrouds.size()));
    }

    // The Marks' lasting Stack point on the newest cloud (the bots' Marks move to the new cover while the old one
    // still stands), registered again whenever the Marks or the clouds change.
    void RefreshCover(ArlokkFight& fight)
    {
        Creature* me = fight.Arlokk();
        uint32 const now = fight.FightMs();
        for (Shroud& s : _shrouds)
            if (s.cover)
            {
                Mechanic::Cancel(me, s.cover);
                s.cover = MechanicHandle{};
            }
        if (_shrouds.empty() || _marks.empty())
            return;
        Shroud& newest = _shrouds.back();
        if (newest.until <= now)
            return;
        BossMechanics::Eligibility marks;
        marks.playersOnly = true;
        for (ObjectGuid const& guid : _marks)
            marks.carriers.insert(guid);
        MechanicRef cover = Mechanic::Stack(me, BossMechanics::Anchor(newest.at), Tune::kShroudRadiusYd, Ms(0));
        if (!cover.IsValid())
            return;
        cover.Persistent(Ms(newest.until - now), Ms(Tune::kShroudTickMs)).Eligible(marks).Within(fight.PlazaBounds())
            .ZTolerance(Tune::kZToleranceYd).NoTelegraph().Tag(TAG_SHROUD_COVER);
        newest.cover = cover.Handle();
        fight.Track(newest.cover);
    }

    // The Marks hiding inside a cloud take its 6% each beat, once per cloud they stand in (the registry ticks the
    // unmarked the same way).
    void MarksInShrouds(ArlokkFight& fight)
    {
        Creature* me = fight.Arlokk();
        for (std::size_t i = 0; i < _marks.size(); ++i)
        {
            Player* p = MarkUnit(fight, i);
            if (!p)
                continue;
            for (Shroud const& s : _shrouds)
                if (p->GetExactDist2d(s.at.GetPositionX(), s.at.GetPositionY()) <= Tune::kShroudRadiusYd
                    && std::fabs(p->GetPositionZ() - s.at.GetPositionZ()) <= Tune::kZToleranceYd)
                    me->CastSpell(p, SPELL_SHROUD_MARK_HIT, true);
        }
    }

    void ExpireShrouds(ArlokkFight& fight, uint32 now)
    {
        Creature* me = fight.Arlokk();
        bool changed = false;
        for (auto it = _shrouds.begin(); it != _shrouds.end();)
        {
            if (now < it->until)
            {
                ++it;
                continue;
            }
            if (it->zone)
                Mechanic::Cancel(me, it->zone);
            if (it->cover)
                Mechanic::Cancel(me, it->cover);
            if (Creature* helper = me->GetMap()->GetCreature(it->helper))
                helper->DespawnOrUnsummon();
            it = _shrouds.erase(it);
            changed = true;
        }
        if (changed)
            RefreshCover(fight);
    }

    // ---- AR17 Rend Flesh ----

    bool Rend(ArlokkFight& fight, bool test)
    {
        Creature* me = fight.Arlokk();
        Unit* tank = me->GetVictim();
        if (!tank || !tank->IsAlive())
            return false;
        uint32 const stacks = DungeonKit::AddStacks(tank, SPELL_REND, 1, me, Tune::kRendCap);
        ++_rends;
        // One line at the swap point and on a test (every stack would be a line every 5 s).
        if (test || stacks >= Tune::kRendSwapStacks)
            Log(fight, "hm-rend", Acore::StringFormat("tank={} stacks={} n={}{}", tank->GetName(), stacks, _rends,
                test ? " test=1" : ""));
        return true;
    }

    // ---- the floor (ArlokkLogic.h: flat, 41.4-41.5) ----

    static float FloorZ(Creature const* me, float x, float y)
    {
        float const z = me->GetMapHeight(x, y, ZgArlokk::kFloorZ + 2.f);
        return z > INVALID_HEIGHT && std::fabs(z - ZgArlokk::kFloorZ) <= ZgArlokk::kFloorDz ? z : ZgArlokk::kFloorZ;
    }

    static bool OnFloor(Creature const* me, float x, float y)
    {
        if (!ZgArlokk::InPlaza(x, y))
            return false;
        float const z = me->GetMapHeight(x, y, ZgArlokk::kFloorZ + 2.f);
        return z > INVALID_HEIGHT && std::fabs(z - ZgArlokk::kFloorZ) <= ZgArlokk::kFloorDz;
    }

    Phase _phase = Phase::Arlokk;
    DungeonKit::LethalGuard _lethal;
    bool _pendingBethekk = false;
    uint32 _now = 0;

    // phase 1
    uint32 _gapMs = Tune::kEndlessEveryMs;
    uint32 _nextProwler = kNever;
    uint32 _endless = 0;
    uint32 _capped = 0;
    uint32 _packDeaths = 0;

    // phase 2
    uint32 _bethekkAt = kNever;
    std::vector<ObjectGuid> _marks;
    uint32 _passAt = kNever;
    uint32 _passes = 0;
    GazeTrack _gaze;
    DungeonKit::PowerMeter _meter;
    std::optional<Feast> _feast;
    uint32 _feasts = 0;
    uint32 _fed = 0;
    std::optional<Bait> _bait;
    std::vector<Shroud> _shrouds;
    uint32 _shroudAt = kNever;
    uint32 _shroudCount = 0;
    uint32 _rendAt = kNever;
    uint32 _rends = 0;
};

// -------------------------------------------------------------------------------------------------------------------
// `.dbtest zg arlokkhm ...`
// -------------------------------------------------------------------------------------------------------------------

namespace
{
    arlokk_bethekk* FindHardMode(ChatHandler* handler, ArlokkFight** fightOut)
    {
        Creature* boss = ZgTest::FindBoss(handler, ZgArlokk::kEntry);
        if (!boss)
            return nullptr;
        ArlokkFight* fight = boss->IsAIEnabled ? dynamic_cast<ArlokkFight*>(boss->AI()) : nullptr;
        arlokk_bethekk* hm = fight ? dynamic_cast<arlokk_bethekk*>(fight->ActiveHardMode()) : nullptr;
        if (!hm)
        {
            handler->SendErrorMessage("{}", "Arlokk: no hard mode fight running (arm it with `.dbtest zg hardmode "
                "arlokk on` on heroic, then pull).");
            return nullptr;
        }
        *fightOut = fight;
        return hm;
    }

    bool HandleInfo(ChatHandler* handler)
    {
        InstanceScript* instance = ZgTest::GmInstance(handler);
        if (!instance)
            return false;
        uint32 const boss = kBossSlot;
        handler->PSendSysMessage("{}: boss {}, pull latch {}, kill slot {} {}; aspects in force {}",
            kBossNames[kKillSlot], DungeonTest::StateName(ZulGurubKit::SlotState(instance, boss)),
            instance->GetData(PullArmedData(boss)), kKillSlot,
            DungeonTest::StateName(ZulGurubKit::SlotState(instance, kKillSlot)), ZulGurubKit::AspectCount(instance));
        return true;
    }

    bool HandleState(ChatHandler* handler)
    {
        ArlokkFight* fight = nullptr;
        arlokk_bethekk* hm = FindHardMode(handler, &fight);
        if (!hm)
            return false;
        handler->PSendSysMessage("Arlokk hard mode: {}", hm->StateLine());
        return true;
    }

    // `fire <bethekk|prowler|shroud|pass|feast|rend>`: bethekk and prowler in phase 1, the rest in phase 2; `shroud`
    // lands on the selected player when they may carry it.
    bool HandleFire(ChatHandler* handler, std::string what)
    {
        ArlokkFight* fight = nullptr;
        arlokk_bethekk* hm = FindHardMode(handler, &fight);
        if (!hm)
            return false;
        Player* who = handler->GetSession() ? handler->getSelectedPlayer() : nullptr;
        if (char const* why = hm->Fire(*fight, what, who))
        {
            handler->SendErrorMessage("Arlokk hard mode: {}: {}.", what, why);
            return false;
        }
        handler->PSendSysMessage("Arlokk hard mode: {} fired.", what);
        return true;
    }

    // `gaze <0-100>`: the Gaze at that value now (phase 2; 100 brings the Feast on the next beat).
    bool HandleGaze(ChatHandler* handler, uint32 points)
    {
        ArlokkFight* fight = nullptr;
        arlokk_bethekk* hm = FindHardMode(handler, &fight);
        if (!hm)
            return false;
        if (char const* why = hm->SetGaze(*fight, points))
        {
            handler->SendErrorMessage("Arlokk hard mode: gaze: {}.", why);
            return false;
        }
        handler->PSendSysMessage("Arlokk hard mode: the Gaze at {}.", std::min(points, Tune::kGazeMax));
        return true;
    }

    ChatCommandTable const& ArlokkHardModeTestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info",  HandleInfo,  SEC_GAMEMASTER, Console::No },
            { "state", HandleState, SEC_GAMEMASTER, Console::No },
            { "fire",  HandleFire,  SEC_GAMEMASTER, Console::No },
            { "gaze",  HandleGaze,  SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_zg_arlokk_hard_mode()
{
    ZgArlokk::RegisterArlokkHardMode([](Creature* /*boss*/) { return std::make_unique<arlokk_bethekk>(); },
        Tune::kHealthPerPlayer);
    ZgTest::RegisterBoss(kKey, ArlokkHardModeTestCommands());
}
