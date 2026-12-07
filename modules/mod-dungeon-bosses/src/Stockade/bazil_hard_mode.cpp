/*
 * mod-dungeon-bosses, Stormwind Stockade D6H: Storm the Room, Bazil Thredd's heroic hard mode (SP 1527-1637, 1705-1717,
 * 1750-1767; rulings 32-39, 42; handoff section 3.5 D6H digest, 3.7, section 7 #12, #13, #20, #23, #24, #25, #28,
 * #30 b, section 10 #20). The package D6 builds at an armed pull (BazilFight.h: RegisterBazilHardMode from this AddSC_;
 * boss_bazil_thredd_rework.cpp is never edited). Pure rules and numbers: BazilHardModeLogic.h (StockadeStormRoom). The
 * lieutenants' tricks are the four bosses' own helpers (HostageTricks.h) with the lieutenant as the owner; the guards
 * are KT-S's GuardRoster, the lanterns KT-S's LanternAssigner.
 *
 * Arming (the instance's, read only here): heroic, 9 or more rescued, the dialogue guard's gossip sets the saved
 * DATA_HARD_MODE (bots never use it, rule 34); at Bazil's pull D6 asks this package's factory and, with one made, sends
 * kVerdictArmed (the instance lights the loot bit at the pull, never at his death, and writes slot 6 at the kill), sets
 * 375,000 health and runs Mode::HardMode (heroic values everywhere: clouds never fade, the ambush, 15% burst, 20%
 * choke, 15% Flurry, 60% + Weakened marks growing by one with no cap). One log line on arming ("stockade-build bazil
 * hardmode armed ...").
 *
 *   The guards   the rescued guards stand at the door roster on the hall side of his door (s7 #12 A), inside the
 *                hall he fights in (s10 #20): at the pull they are freed where they stand (faction 495, GuardRoster
 *                Free; line 60), each with his origin trio and Hamhock's trio holding two duels.
 *   HM1 stream   one Stockade Rioter every 5 s from 5 s through his door (D6 tracks it: Riled from his shout, which
 *                no longer calls a wave; the heroic ambush when it reaches smoke out of a duel).
 *   HM2 duels    each new rioter goes to a free guard with room (rule 43: fewest duels, nearest); a guard dies 30 s
 *                into the same duel (a red BM timer ring under him; line 61 at 10 s left); killing his rioter frees
 *                him. A rioter with no guard to fight goes for the players.
 *   HM3          a free guard with no rioter hits Bazil (or a pinned Marzon) for 190 a second (scripted, no armor).
 *   HM4 perks    per living guard of the trio: Targorr's Shield Bash stops a lieutenant's trick (one per 60 s each),
 *                Dextren's torch burns the cloud nearest him (one per 60 s each), Kam's leftover bombs hit the rioters
 *                within 5 yd of the door for 2,500 (one per 15 s each, thrown as a stream rioter comes in), Hamhock's
 *                two duels at once.
 *   Smoke        a guard 10 s in a cloud dies (the choke look from 7 s); never at Lights Out (his own light).
 *   HM5 70%      a lieutenant every 12 s in dungeon order (line 15), 15,000 each, ordinary threat, a trick every 10 s
 *                on a guard (rule 43: no other trick, Stalk or mark on him, the nearest): the Headsman's Execution
 *                (Targorr's, a flat 5,000 shield, kick after the break), the Bottle Man's Raised Rioter (Dextren's
 *                raise and Gnaw, 3,750, kick or stun the Gnaw), the Sapper's keg and spark (Kam's: stamp 20%, 60% if
 *                Singed; missed 60% + Weakened within 8 yd), the Brute's toss (Hamhock's: catch 25%, dropped 30% to
 *                everyone).
 *   HM6 40%      Marzon the Silent Blade (line 16; a new entry, 112,500, passive, hidden in the smoke: unselectable,
 *                immune, invisible) Stalks a guard in clear air every 20 s: he stands over him for 8 s; 11,250 from
 *                the group (DungeonKit::DamageLedger credits players only) breaks it, else the guard dies.
 *   HM7          four or more free guards (no duel) at the Stalk's start pin him: 5 s more in the open at +50% taken
 *                (Pinned), the free guards on him (line 63). He escapes at 0 health (LethalGuard) or at Bazil's death:
 *                his line 0, the smoke at his feet, gone; no loot (s7 #25 A, the lore reason).
 *   HM8 20%      Lights Out (line 17, the lamps smashed): the room smoke (V's SV 90951 on a stalker at the hall's
 *                center); clear air only within 5 yd of each living guard (8 yd for Dextren's trio), each lantern's
 *                glow on its guard; SmokeAt tells D6 (Choking, Shrouded, the no-warning marks and ambushes in the
 *                dark); 20% Nature every 2 s to a player in the dark outside the clouds (D6's clouds tick there); the
 *                guards hold their ground (rooted; a toss unroots its victim); the bots' lanterns by per-player
 *                assignment (KT-S LanternAssigner, s7 #23 A, the tank's nearest Bazil); every lantern the Flurry's
 *                cone touches is dark for 6 s; his dash goes out of the light; the bot tank's Flurry spares lit
 *                lanterns (BM-S protect list on the guard entry with LitCondition).
 *   HM9          marks past the fight's players fall on guards (D6 marks each with a 1-body Soak; an unsoaked mark
 *                kills its guard here).
 *
 * Cleanup (RB-1): OnEnd (first in D6's cleanup: a wipe, an evade or his death) clears every trick, the lanterns, the
 * room smoke, Marzon (his escape line on a kill), the guards' auras, root and faction (back to the door's 35, immune to
 * creatures), the roster; D6's summons.DespawnAll takes the lieutenants, Marzon, the rioters and the stalkers. The
 * instance runs the guards in again after a wipe (s3.7: the count from the four bosses stands). Nothing is saved here.
 *
 * `.dbtest stockade stormroom state|rioter|lieutenant [key]|trick|marzon|stalk|lightsout|torch`.
 *
 * Mirrored code (AGENTS.md credit rule): none. The package shape follows this module's Uldaman archaedas_hard_mode.cpp
 * and Gnomeregan thermaplugg_hard_mode.cpp (our code).
 */

#include "BazilFight.h"
#include "BazilHardModeLogic.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "CreatureAI.h"
#include "DextrenLogic.h"
#include "DungeonKit.h"
#include "DungeonKitFields.h"
#include "DungeonKitGuards.h"
#include "DungeonKitLanterns.h"
#include "DungeonKitLedger.h"
#include "HostageTricks.h"
#include "InstanceScript.h"
#include "Map.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "ScriptedCreature.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "StockadeKit.h"
#include "StockadeRework.h"
#include "StockadeTestCommand.h"
#include "StringFormat.h"
#include "TargorrLogic.h"
#include "TemporarySummon.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <deque>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

using namespace Acore::ChatCommands;
using namespace StockadeRework;
using namespace StockadeStormRoom;
using BossMechanics::MechanicRef;
using DungeonKit::GuardState;
using DungeonKit::Vec2;
using StockadeBazil::BazilFight;
using StockadeBazil::BazilHardMode;

namespace
{
    char constexpr kKey[] = "stormroom";

    Milliseconds Ms(uint64 ms)
    {
        return Milliseconds(ms);
    }

    Vec2 XY(WorldObject const* o)
    {
        return DungeonKit::PlaneOf(o);
    }

    Vec2 XY(Position const& p)
    {
        return { p.GetPositionX(), p.GetPositionY() };
    }

    bool Live(Creature const* c)
    {
        return c && c->IsInWorld() && c->IsAlive();
    }

    // The engine's max health from a new create health (D6's way, the Gnomeregan / Uldaman hard modes' way).
    void SetCreatureHealth(Creature* creature, uint32 health)
    {
        if (!Live(creature) || !health)
            return;
        creature->SetCreateHealth(health);
        creature->SetStatFlatModifier(UNIT_MOD_HEALTH, BASE_VALUE, static_cast<float>(health));
        creature->UpdateMaxHealth();
        creature->SetHealth(creature->GetMaxHealth());
    }

    void Say(Creature* who, uint8 group, WorldObject const* target = nullptr)
    {
        if (Live(who) && who->IsAIEnabled && who->AI())
            who->AI()->Talk(group, target);
    }

    // Rule 30: a friendly unit dies through DealDamage with skipCombat (no player death, no fight), then Kill if he
    // still stands.
    void KillGuard(Unit* killer, Creature* guard)
    {
        if (!Live(guard))
            return;
        Unit::DealDamage(killer, guard, guard->GetHealth(), nullptr, DIRECT_DAMAGE, SPELL_SCHOOL_MASK_NORMAL, nullptr,
            false, true, nullptr, true);
        if (guard->IsAlive() && killer)
            Unit::Kill(killer, guard);
    }

    class StormTheRoom;

    // `.dbtest stockade stormroom` and the lieutenants' interrupt hook find the running package by Bazil's guid (the
    // command may come from another thread: one lock; the Uldaman and Gnomeregan precedent).
    std::mutex& RunningLock()
    {
        static std::mutex lock;
        return lock;
    }

    std::unordered_map<uint64, StormTheRoom*>& Running()
    {
        static std::unordered_map<uint64, StormTheRoom*> running;
        return running;
    }

    // What the kit's and the tricks' callbacks queue for the package's next tick (rule 41: they only record).
    struct TrickEnd
    {
        std::size_t lieutenant = 0;
        ObjectGuid victim;
        HostageTricks::Outcome outcome = HostageTricks::Outcome::Cleared;
    };

    struct GuardDeath
    {
        ObjectGuid guard;
        uint8 trio = DungeonKit::kNoTrio;
    };

    struct DuelEndNote
    {
        ObjectGuid guard;
        ObjectGuid rioter;
        DungeonKit::DuelEnd why = DungeonKit::DuelEnd::Canceled;
    };

    struct Events
    {
        std::vector<TrickEnd> trickEnds;
        std::vector<GuardDeath> guardDeaths;
        std::vector<DuelEndNote> duelEnds;
    };

    char const* DuelEndName(DungeonKit::DuelEnd why)
    {
        switch (why)
        {
            case DungeonKit::DuelEnd::RioterDied:
                return "rioter-died";
            case DungeonKit::DuelEnd::GuardDied:
                return "guard-died";
            case DungeonKit::DuelEnd::TimedOut:
                return "timed-out";
            default:
                return "canceled";
        }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The package: one per armed pull (D6 owns it and destroys it after OnEnd)
    // ----------------------------------------------------------------------------------------------------------------
    class StormTheRoom final : public BazilHardMode
    {
    public:
        explicit StormTheRoom(BazilFight& fight) : _fight(fight), _bash(Tune::kBashPeriodMs),
            _torch(Tune::kTorchPeriodMs), _bombs(Tune::kBombPeriodMs), _events(std::make_shared<Events>())
        {
            if (Creature* boss = fight.Boss())
            {
                _boss = boss->GetGUID();
                _map = boss->GetMap();
            }
            std::lock_guard<std::mutex> guard(RunningLock());
            Running()[_boss.GetRawValue()] = this;
        }

        ~StormTheRoom() override
        {
            Unregister();
        }

        // ---- the hooks ----------------------------------------------------------------------------------------------

        void OnEngage(BazilFight& fight) override
        {
            Creature* boss = fight.Boss();
            InstanceScript* instance = fight.Instance();
            if (!boss || !instance)
                return;
            ConfigureRoster();
            _guards.ShieldFrom(boss->GetGUID());

            uint32 const mask = fight.RescuedMask();
            uint32 freed = 0;
            std::array<uint32, kTrioCount> perTrio{};
            for (uint32 bit = 0; bit < kHostageCount; ++bit)
            {
                if (!(mask & (1u << bit)))
                    continue;
                Creature* guard = RescuedGuard(instance, bit);
                if (!Live(guard))
                    continue;
                uint32 const trio = TrioOfBit(bit);
                if (!_guards.Track(guard, uint8(trio), GuardState::Free, DuelCapacityOf(trio)))
                    continue;
                guard->SetHomePosition(guard->GetPosition());
                guard->CastSpell(guard, SPELL_BROKEN_CHAINS, true);
                GuardInfo info;
                info.guid = guard->GetGUID();
                info.trio = uint8(trio);
                info.bit = bit;
                _info.push_back(info);
                ++perTrio[trio];
                ++freed;
            }
            _streamDueMs = Tune::kStreamFirstMs;
            _engaged = true;
            fight.Say(YELL_STORM_START);
            if (!_info.empty())
                Say(GuardCreature(_info.front().guid), GUARD_YELL_HOLD_DOOR);
            // One log line on arming (section 3.7, ruling 33).
            fight.Log("hardmode", Acore::StringFormat("armed health={} mask=0x{:03X} rescued={} guards={} "
                "trios={}/{}/{}/{} places={} stream={}s guard-dps={}", boss->GetMaxHealth(), mask, RescuedCount(mask),
                freed, perTrio[TRIO_TARGORR], perTrio[TRIO_DEXTREN], perTrio[TRIO_KAM], perTrio[TRIO_HAMHOCK],
                DuelPlaces(mask), Tune::kStreamEveryMs / 1000, Tune::kGuardDps));
        }

        void OnUpdate(BazilFight& fight, uint32 diff) override
        {
            Creature* boss = fight.Boss();
            if (!_engaged || !boss)
                return;
            uint64 const now = fight.ClockMs();

            _guards.Update(boss, diff);
            if (_lights.Armed())
                _lights.Update(boss, diff);
            for (Lieutenant& l : _lieutenants)
                UpdateTricks(l, diff);
            FlushEvents(fight);

            UpdateStream(fight, now);
            UpdateBombs(fight, now);
            UpdateLieutenants(fight, now);
            UpdateMarzon(fight, now);

            _pollMs += diff;
            if (_pollMs >= Tune::kPollMs)
            {
                uint32 const elapsed = _pollMs;
                _pollMs = 0;
                PollGuards(fight, now, elapsed);
                PollCorpses(fight);
                UpdateTorch(fight, now);
                if (_lightsOut)
                {
                    SyncGlows();
                    HoldGround(fight);
                }
            }
            if (_lightsOut && now >= _roomChokeDueMs)
            {
                _roomChokeDueMs = StockadeBazil::NextDue(_roomChokeDueMs, Tune::kRoomChokeTickMs, now);
                RoomChoke(fight);
            }
        }

        std::vector<float> HealthThresholds() const override
        {
            return StockadeStormRoom::HealthThresholds();
        }

        void OnHealthPct(BazilFight& fight, float pct) override
        {
            if (pct >= Tune::kLieutenantPct)
                CallLieutenants(fight);
            else if (pct >= Tune::kMarzonPct)
                CallMarzon(fight);
            else
                LightsOut(fight);
        }

        bool ReplacesRally() const override { return true; }

        void OnRally(BazilFight& fight) override
        {
            fight.Log("hm-shout", Acore::StringFormat("rioters={} (HM1: Riled, no wave)", fight.Rioters().size()));
        }

        void OnRioterSummoned(BazilFight& fight, Creature* rioter) override
        {
            Creature* boss = fight.Boss();
            if (!boss || !Live(rioter))
                return;
            _seenRioters[rioter->GetGUID()] = rioter->GetPosition();
            ObjectGuid const pick = _guards.PickDuelGuard(rioter);
            Creature* guard = GuardCreature(pick);
            if (guard && _guards.StartDuel(boss, guard, rioter))
            {
                ++_duels;
                fight.Log("hm-duel", Acore::StringFormat("rioter={} guard={} trio={} duels={}",
                    rioter->GetGUID().GetCounter(), guard->GetGUID().GetCounter(), uint32(_guards.TrioOf(pick)),
                    _guards.Duels().Size()));
                return;
            }
            ++_loose;
            fight.Log("hm-loose", Acore::StringFormat("rioter={} (no guard with room) loose={}",
                rioter->GetGUID().GetCounter(), _loose));
        }

        bool RioterMayAmbush(BazilFight& /*fight*/, Creature* rioter) override
        {
            return rioter && !_guards.Duels().ByRioter(rioter->GetGUID().GetRawValue());
        }

        std::optional<bool> SmokeAt(BazilFight const& /*fight*/, Position const& at) const override
        {
            if (!_lightsOut)
                return std::nullopt;
            return !_lights.InLight(at);
        }

        std::optional<Position> DashTarget(BazilFight& fight) override
        {
            Creature* boss = fight.Boss();
            if (!_lightsOut || !boss)
                return std::nullopt;
            std::vector<LightCircle> const lights = LightCircles();
            std::optional<Vec2> const spot = DarkSpot(XY(boss), boss->GetOrientation(), lights);
            if (!spot)
            {
                fight.Log("hm-dash-dark", "no dark spot on the rings: the nearest cloud");
                return std::nullopt;
            }
            return FloorAt(*spot, boss->GetPositionZ());
        }

        void OnFlurry(BazilFight& fight, float /*facing*/, float /*coneDeg*/, float /*radiusYd*/) override
        {
            _flurryDarkened = 0;
            if (_lightsOut)
                fight.Log("hm-flurry", Acore::StringFormat("lanterns={}", _lights.Lanterns().size()));
        }

        void OnFlurryTick(BazilFight& fight, float facing, float coneDeg, float radiusYd) override
        {
            Creature* boss = fight.Boss();
            if (!_lightsOut || !boss)
                return;
            for (ObjectGuid const& lantern : _lights.Lanterns())
            {
                if (!_lights.Usable(lantern))
                    continue;
                Creature* guard = GuardCreature(lantern);
                if (!Live(guard) || !FlurryDarkens(XY(boss), facing, coneDeg, radiusYd, XY(guard)))
                    continue;
                if (_lights.Darken(boss, lantern, Ms(Tune::kLanternDarkMs)))
                {
                    ++_flurryDarkened;
                    ++_darkened;
                    fight.Log("hm-lantern-dark", Acore::StringFormat("guard={} trio={} flurry-total={}",
                        guard->GetGUID().GetCounter(), uint32(_guards.TrioOf(lantern)), _flurryDarkened));
                }
            }
        }

        std::vector<ObjectGuid> ExtraMarkTargets(BazilFight& fight, uint32 count) override
        {
            uint64 const now = fight.ClockMs();
            std::vector<MarkCandidate> candidates;
            std::vector<ObjectGuid> guids;
            for (GuardInfo const& g : _info)
            {
                if (!Live(GuardCreature(g.guid)) || _guards.StateOf(g.guid) != GuardState::Free)
                    continue;
                candidates.push_back({ g.guid.GetRawValue(), Held(g.guid, now), g.lastMarkedMs });
                guids.push_back(g.guid);
            }
            std::vector<ObjectGuid> out;
            for (std::size_t i : PickMarkGuards(candidates, count))
            {
                out.push_back(guids[i]);
                if (GuardInfo* info = Info(guids[i]))
                    info->lastMarkedMs = now ? now : 1;
            }
            _guardMarks += uint32(out.size());
            fight.Log("hm-guard-marks", Acore::StringFormat("asked={} marked={} guards={}", count, out.size(),
                candidates.size()));
            return out;
        }

        void OnGuardStruck(BazilFight& fight, ObjectGuid guard, ObjectGuid soakedBy) override
        {
            Creature* c = GuardCreature(guard);
            if (!soakedBy.IsEmpty())
            {
                ++_guardMarksSoaked;
                fight.Log("hm-guard-mark-soaked", Acore::StringFormat("guard={}", guard.GetCounter()));
                return;
            }
            if (!Live(c))
                return;
            KillGuard(fight.Boss(), c);
            ++_guardMarksLost;
            fight.Log("hm-guard-mark-lost", Acore::StringFormat("guard={} trio={}", guard.GetCounter(),
                uint32(_guards.TrioOf(guard))));
        }

        void OnEnd(BazilFight& fight, bool won) override
        {
            Creature* boss = fight.Boss();
            for (Lieutenant& l : _lieutenants)
                ClearTricks(l);
            _events->trickEnds.clear();
            if (Creature* marzon = Get(_marzon))
            {
                if (won && Live(marzon) && !_marzonGone)
                    Escape(fight, marzon, "bazil-dead");
            }
            if (boss)
                _lights.Disarm(boss);
            for (GuardInfo const& g : _info)
                StandDown(fight, GuardCreature(g.guid));
            if (boss)
                _guards.Clear(boss, false);
            fight.Log("hardmode-end", Acore::StringFormat("won={} guards-left={} duels={} loose={} tricks={} "
                "saved={} lost={} bashed={} torches={} bombs={} stalks={} broken={} pins={} marks={} marks-lost={} "
                "darkened={} choked={}", won ? 1 : 0, LivingGuards(), _duels, _loose, _tricks, _tricksSaved,
                _tricksLost, _bash.Uses(), _torch.Uses(), _bombs.Uses(), _stalks, _stalksBroken, _pins, _guardMarks,
                _guardMarksLost, _darkened, _guardsChoked));
            _engaged = false;
            Unregister();
        }

        void DescribeExtra(BazilFight& /*fight*/, BossMechanics::Descriptor& d) override
        {
            using BossMechanics::Who;
            d.targets.emplace_back(uint32(NPC_RAISED_RIOTER), kKillRaised, Who::Dps);
            for (LieutenantInfo const& l : kLieutenants)
                d.targets.emplace_back(l.entry, kKillLieutenant, Who::Dps);
            // F46: the rioter of the oldest duel (KT-S's shared cell), above the other rioters (D6's 2).
            d.targets.emplace_back(uint32(NPC_STOCKADE_RIOTER), kKillOldestDuel, Who::Dps,
                _guards.OldestDuelCondition());
            d.targets.emplace_back(uint32(NPC_MARZON_COPY), kKillMarzon, Who::Dps);
            d.ignores.emplace_back(uint32(NPC_MARZON_COPY), BossMechanics::Condition::HasAura(SPELL_MARZON_HIDDEN));
            d.ignores.emplace_back(uint32(NPC_ROOM_SMOKE_STALKER));
            d.ignores.emplace_back(uint32(NPC_POWDER_KEG));
            // The interrupt list (SP: the Headsman's Execution and the Raised Rioter's Gnaw); the Execution is immune
            // while Headsman's Guard holds (Targorr's hold, D1).
            d.interrupts.emplace_back(uint32(NPC_HEADSMAN), uint32(StockadeTargorr::SPELL_EXECUTION), kKickExecution);
            d.interrupts.emplace_back(uint32(NPC_RAISED_RIOTER), uint32(StockadeDextren::SPELL_DW_GNAW), kKickGnaw);
            d.holds.push_back(BossMechanics::HoldEntry::Interrupts(NPC_HEADSMAN,
                StockadeTargorr::SPELL_HEADSMANS_GUARD));
            // HM8 (BM-S F51, KT-S): the bot tank's Flurry spares every lit lantern (the guard entry while his lantern
            // is usable; nobody before Lights Out).
            d.frontalProtects.emplace_back(uint32(NPC_RESCUED_GUARD), BossMechanics::kFrontalProtectWeight,
                _lights.LitCondition());
        }

        std::string Describe() const override
        {
            uint32 living = 0;
            for (GuardInfo const& g : _info)
                if (_guards.StateOf(g.guid) == GuardState::Free)
                    ++living;
            std::string out = Acore::StringFormat("stormroom: guards={} duels={} stream={} loose={} lieutenants={} "
                "tricks={} saved={} lost={} bashed={} torches={} bombs={} marzon={} stalks={} broken={} pins={} "
                "lightsout={} lanterns={} darkened={} guard-marks={}/{}", living, _guards.Duels().Size(), _streamCount,
                _loose, _lieutenants.size(), _tricks, _tricksSaved, _tricksLost, _bash.Uses(), _torch.Uses(),
                _bombs.Uses(), _marzon.IsEmpty() ? "none" : (_marzonGone ? "gone" : "up"), _stalks, _stalksBroken,
                _pins, _lightsOut ? 1 : 0, _lights.Lanterns().size(), _darkened, _guardMarksLost, _guardMarks);
            for (Lieutenant const& l : _lieutenants)
                out += Acore::StringFormat(" | {} {}", kLieutenants[l.index].key, l.dead ? "dead" : "up");
            return out;
        }

        // ---- `.dbtest` and the lieutenants' hook --------------------------------------------------------------------

        std::string TestRioter()
        {
            return SpawnStreamRioter(_fight) ? std::string() : "The rioter was not summoned (see the log).";
        }

        std::string TestLieutenant(std::optional<std::size_t> index)
        {
            std::size_t i = index ? *index : 0;
            if (!index)
                while (i < kLieutenants.size() && _spawned[i])
                    ++i;
            if (i >= kLieutenants.size())
                return "Every lieutenant has come already.";
            if (_spawned[i])
                return "That lieutenant has come already this pull.";
            SpawnLieutenant(_fight, i, true);
            return {};
        }

        std::string TestTricks()
        {
            uint32 started = 0;
            for (Lieutenant& l : _lieutenants)
                if (!l.dead)
                {
                    l.nextTrickMs = _fight.ClockMs();
                    ++started;
                }
            return started ? std::string() : "No living lieutenant.";
        }

        std::string TestMarzon()
        {
            if (!_marzon.IsEmpty())
                return "Marzon has come already this pull.";
            CallMarzon(_fight);
            return {};
        }

        std::string TestStalk()
        {
            if (!Live(Get(_marzon)) || _marzonGone)
                return "Marzon is not in the fight (fire `marzon` first).";
            if (_stalk.Running())
                return "A Stalk is running.";
            _nextStalkMs = _fight.ClockMs();
            return {};
        }

        std::string TestLightsOut()
        {
            if (_lightsOut)
                return "Lights Out has begun already.";
            LightsOut(_fight);
            return {};
        }

        std::string TestTorch()
        {
            _torch.Reset();
            return UpdateTorch(_fight, _fight.ClockMs()) ? std::string()
                : "No living guard of Dextren's trio, or no cloud.";
        }

        // A lieutenant's spell failed (OnSpellFailed): the Headsman's channel kicked, or a bar cut short.
        void OnLieutenantSpellFailed(ObjectGuid lieutenant, uint32 spellId)
        {
            for (Lieutenant& l : _lieutenants)
            {
                if (l.guid != lieutenant)
                    continue;
                if (spellId == StockadeTargorr::SPELL_EXECUTION && l.execution)
                    l.execution->OnInterrupted();   // D1 report 4.3: the trick acts on it at its next Update
                else if ((spellId == SPELL_RAISE_BAR || spellId == SPELL_LIGHT_BAR) && l.barEndsMs)
                {
                    // Rule 15: a bar that did not finish takes its round with it and tries again in 1 s.
                    l.barEndsMs = 0;
                    l.victim.Clear();
                    l.nextTrickMs = _fight.ClockMs() + Tune::kRetryMs;
                    _fight.Log("hm-bar-failed", Acore::StringFormat("lt={} spell={}", kLieutenants[l.index].key,
                        spellId));
                }
                return;
            }
        }

    private:
        struct GuardInfo
        {
            ObjectGuid guid;
            uint8 trio = DungeonKit::kNoTrio;
            uint32 bit = kHostageCount;
            StockadeStormRoom::GuardCloudClock cloud;
            uint64 lastMarkedMs = 0;
            uint64 lastStalkedMs = 0;
            bool choking = false;
            bool glowing = false;
            bool rooted = false;
        };

        struct Lieutenant
        {
            std::size_t index = 0;
            ObjectGuid guid;
            uint64 nextTrickMs = 0;
            uint64 barEndsMs = 0;           // the Bottle Man's raise or the Sapper's light (0: no bar)
            uint64 bashAtMs = 0;            // a Shield Bash queued on this round (0: none)
            ObjectGuid victim;              // the guard of the open round
            bool dead = false;
            std::unique_ptr<HostageTricks::Execution> execution;
            std::unique_ptr<HostageTricks::Gnaw> gnaw;
            std::unique_ptr<HostageTricks::KegSpark> keg;
            std::unique_ptr<HostageTricks::GuardToss> toss;
        };

        // ---- small helpers ----------------------------------------------------------------------------------------

        Creature* Get(ObjectGuid guid) const
        {
            return _map && !guid.IsEmpty() ? _map->GetCreature(guid) : nullptr;
        }

        Creature* GuardCreature(ObjectGuid guid) const
        {
            return Get(guid);
        }

        GuardInfo* Info(ObjectGuid guid)
        {
            for (GuardInfo& g : _info)
                if (g.guid == guid)
                    return &g;
            return nullptr;
        }

        Position FloorAt(Vec2 p, float zHint) const
        {
            float z = _map ? _map->GetHeight(p.x, p.y, zHint + 2.f) : zHint;
            if (z <= INVALID_HEIGHT || std::fabs(z - zHint) > 3.f)
                z = zHint;
            return Position(p.x, p.y, z, 0.f);
        }

        uint32 LivingGuards() const
        {
            uint32 n = 0;
            for (GuardInfo const& g : _info)
                if (Live(Get(g.guid)) && _guards.StateOf(g.guid) == GuardState::Free)
                    ++n;
            return n;
        }

        std::vector<Creature*> LivingOfTrio(uint32 trio) const
        {
            std::vector<Creature*> out;
            for (GuardInfo const& g : _info)
                if (g.trio == trio && _guards.StateOf(g.guid) == GuardState::Free)
                    if (Creature* c = Get(g.guid); Live(c))
                        out.push_back(c);
            return out;
        }

        // A guard some trick, the Stalk or a recent mark already holds (rule 43 / rule 46).
        bool Held(ObjectGuid guard, uint64 now) const
        {
            for (Lieutenant const& l : _lieutenants)
                if (l.victim == guard)
                    return true;
            if (_stalk.Running() && _stalkGuard == guard)
                return true;
            for (GuardInfo const& g : _info)
                if (g.guid == guard && g.lastMarkedMs && now < g.lastMarkedMs + 2 * StockadeBazil::Tune::kMarkWarnMs)
                    return true;
            return false;
        }

        std::vector<LightCircle> LightCircles() const
        {
            std::vector<LightCircle> out;
            for (ObjectGuid const& lantern : _lights.Lanterns())
            {
                if (!_lights.Usable(lantern))
                    continue;
                if (Creature* c = Get(lantern); Live(c))
                    out.push_back({ XY(c), LanternRadiusOf(_guards.TrioOf(lantern)) });
            }
            return out;
        }

        void Unregister()
        {
            std::lock_guard<std::mutex> guard(RunningLock());
            auto it = Running().find(_boss.GetRawValue());
            if (it != Running().end() && it->second == this)
                Running().erase(it);
        }

        // ---- the guards ---------------------------------------------------------------------------------------------

        void ConfigureRoster()
        {
            std::shared_ptr<Events> const events = _events;
            DungeonKit::GuardRosterSpec spec;
            spec.hitPerSec = Tune::kGuardDps;
            spec.hitReach = Tune::kGuardHitReachYd;
            spec.duelLength = Ms(Tune::kDuelMs);
            spec.killOnTimeout = true;
            spec.duelRing = true;
            spec.autoEngage = true;
            spec.onDuelEnd = [events](Creature* guard, Creature* rioter, DungeonKit::DuelEnd why)
            {
                events->duelEnds.push_back({ guard ? guard->GetGUID() : ObjectGuid::Empty,
                    rioter ? rioter->GetGUID() : ObjectGuid::Empty, why });
            };
            spec.onGuardDied = [events](ObjectGuid guard, uint8 trio)
            {
                events->guardDeaths.push_back({ guard, trio });
            };
            _guards.Configure(std::move(spec));
        }

        void FlushEvents(BazilFight& fight)
        {
            Events events;
            std::swap(events, *_events);
            for (DuelEndNote const& d : events.duelEnds)
                fight.Log("hm-duel-end", Acore::StringFormat("guard={} rioter={} why={}", d.guard.GetCounter(),
                    d.rioter.GetCounter(), DuelEndName(d.why)));
            for (GuardDeath const& g : events.guardDeaths)
            {
                if (GuardInfo* info = Info(g.guard))
                    info->choking = info->glowing = info->rooted = false;
                fight.Log("hm-guard-dead", Acore::StringFormat("guard={} trio={} left={}", g.guard.GetCounter(),
                    uint32(g.trio), LivingGuards()));
            }
            for (TrickEnd const& t : events.trickEnds)
                OnTrickEnd(fight, t);
        }

        // Every 250 ms: the duels' last 10 s (line 61) and, before Lights Out, a guard 10 s in a cloud dies.
        void PollGuards(BazilFight& fight, uint64 now, uint32 elapsed)
        {
            for (DungeonKit::Duel const& d : _guards.Duels().All())
            {
                uint32 const left = _guards.Duels().LeftMs(d.id, _guards.NowMs());
                if (!left || left > Tune::kLastSecondsMs || !_lastSecondsSaid.insert({ d.guard, d.startMs }).second)
                    continue;
                if (now >= _lastGuardLineMs + Tune::kGuardLineGapMs)
                {
                    _lastGuardLineMs = now;
                    Say(Get(ObjectGuid(d.guard)), GUARD_YELL_LAST_SECONDS);
                }
            }
            if (_lightsOut)
                return;
            Creature* boss = fight.Boss();
            for (GuardInfo& g : _info)
            {
                Creature* guard = Get(g.guid);
                if (!Live(guard) || _guards.StateOf(g.guid) != GuardState::Free)
                    continue;
                CloudStep const step = g.cloud.Update(fight.InCloud(guard->GetPosition()), elapsed);
                if (step == CloudStep::Choking && boss)
                {
                    if (!guard->HasAura(StockadeBazil::SPELL_CHOKING))
                        boss->AddAura(StockadeBazil::SPELL_CHOKING, guard);
                    else if (Aura* aura = guard->GetAura(StockadeBazil::SPELL_CHOKING))
                        aura->RefreshDuration();
                    if (!g.choking)
                        fight.Log("hm-guard-choking", Acore::StringFormat("guard={} in-cloud={}ms", g.guid.GetCounter(),
                            g.cloud.InCloudMs()));
                    g.choking = true;
                }
                else if (step == CloudStep::Clear)
                    g.choking = false;
                else if (step == CloudStep::Dead)
                {
                    KillGuard(boss, guard);
                    ++_guardsChoked;
                    fight.Log("hm-guard-choked", Acore::StringFormat("guard={} trio={}", g.guid.GetCounter(),
                        uint32(g.trio)));
                }
            }
        }

        // The rioters' corpses: their spots for the Bottle Man's raise; the bodies leave 5 s after (D6's waves' way).
        void PollCorpses(BazilFight& /*fight*/)
        {
            for (auto it = _seenRioters.begin(); it != _seenRioters.end();)
            {
                Creature* c = Get(it->first);
                if (Live(c))
                {
                    it->second = c->GetPosition();
                    ++it;
                    continue;
                }
                if (StockadeBazil::OnHallFloor(XY(it->second)) && !InsideProp(XY(it->second)))
                {
                    _corpseSpots.push_back(it->second);
                    while (_corpseSpots.size() > Tune::kCorpseSpotsKept)
                        _corpseSpots.pop_front();
                }
                if (c && c->IsInWorld())
                    c->DespawnOrUnsummon(Ms(5000));
                it = _seenRioters.erase(it);
            }
        }

        // A guard after a trick: back on his duel's rioter, else on Bazil (the toss clears his motion).
        void ReAim(Creature* guard)
        {
            if (!Live(guard) || _guards.StateOf(guard->GetGUID()) != GuardState::Free)
                return;
            std::vector<DungeonKit::Duel> const mine = _guards.Duels().Of(guard->GetGUID().GetRawValue());
            for (DungeonKit::Duel const& d : mine)
                if (Creature* rioter = Get(ObjectGuid(d.rioter)); Live(rioter))
                {
                    _guards.Fight(guard, rioter);
                    return;
                }
            if (Creature* boss = _fight.Boss(); Live(boss) && !_lightsOut)
                _guards.Fight(guard, boss);
        }

        // The end of the fight (RB-1): the hard mode's traces off a guard, back to the door roster's state (faction
        // 35, immune to creatures, passive). After a wipe the instance runs every roster guard in again.
        void StandDown(BazilFight& /*fight*/, Creature* guard)
        {
            if (!Live(guard))
                return;
            guard->SetControlled(false, UNIT_STATE_ROOT);
            for (uint32 const spell : { uint32(SPELL_LANTERN_LIGHT), uint32(SPELL_LANTERN_LIGHT_WIDE),
                    uint32(SPELL_STALKED), uint32(SPELL_TORCH), uint32(StockadeBazil::SPELL_CHOKING) })
                guard->RemoveAurasDueToSpell(spell);
            guard->AttackStop();
            guard->CombatStop(true);
            guard->SetFaction(DungeonKit::kFactionBound);
            guard->SetImmuneToNPC(true);
            guard->SetReactState(REACT_PASSIVE);
        }

        // ---- HM1 the stream and HM4 Kam's bombs ---------------------------------------------------------------------

        void UpdateStream(BazilFight& fight, uint64 now)
        {
            if (now < _streamDueMs)
                return;
            _streamDueMs = StockadeBazil::NextDue(_streamDueMs, Tune::kStreamEveryMs, now);
            SpawnStreamRioter(fight);
        }

        bool SpawnStreamRioter(BazilFight& fight)
        {
            uint64 const now = fight.ClockMs();
            std::size_t const live = fight.Rioters().size();
            if (live >= Tune::kStreamLiveCeiling)
            {
                if (!_streamCeilingLogged)
                    fight.Log("hm-stream-ceiling", Acore::StringFormat("live={} ceiling={}", live,
                        Tune::kStreamLiveCeiling));
                _streamCeilingLogged = true;
                return false;
            }
            Position at = FloorAt(StockadeBazil::RioterSpot(_streamCount % 8), kRioterEntry.z);
            at.SetOrientation(kRioterEntry.o);
            ++_streamCount;
            // D6 tracks it (Riled, the ambush) and calls OnRioterSummoned: the duel is given there.
            Creature* rioter = fight.Summon(NPC_STOCKADE_RIOTER, at, 0, true);
            if (!rioter)
            {
                fight.Log("hm-stream-refused", Acore::StringFormat("n={}", _streamCount));
                return false;
            }
            SetCreatureHealth(rioter, Tune::kRioterHealth);
            fight.Log("hm-stream", Acore::StringFormat("n={} live={} duels={} loose={}", _streamCount, live + 1,
                _guards.Duels().Size(), _loose));
            if (!_bombDueMs && _bombs.Ready(now, uint32(LivingOfTrio(TRIO_KAM).size())))
                _bombDueMs = now + Tune::kBombDelayMs;
            return true;
        }

        void UpdateBombs(BazilFight& fight, uint64 now)
        {
            if (!_bombDueMs || now < _bombDueMs)
                return;
            _bombDueMs = 0;
            std::vector<Creature*> const kam = LivingOfTrio(TRIO_KAM);
            if (kam.empty())
                return;
            std::vector<Creature*> targets;
            for (ObjectGuid const& guid : fight.Rioters())
                if (Creature* r = Get(guid); Live(r) && !r->HasAura(StockadeBazil::SPELL_INTO_THE_SMOKE)
                    && InBombReach(XY(r)))
                    targets.push_back(r);
            if (targets.empty())
                return;     // not used: the next stream rioter tries again
            Creature* thrower = kam[_bombThrower++ % kam.size()];
            for (Creature* r : targets)
                thrower->CastSpell(r, SPELL_LEFTOVER_BOMB, true);
            _bombs.Use(now);
            fight.Log("hm-bomb", Acore::StringFormat("guard={} rioters={} damage={} kam-guards={}",
                thrower->GetGUID().GetCounter(), targets.size(), Tune::kBombDamage, kam.size()));
        }

        // ---- HM4 Dextren's torch ------------------------------------------------------------------------------------

        bool UpdateTorch(BazilFight& fight, uint64 now)
        {
            std::vector<Creature*> const dextren = LivingOfTrio(TRIO_DEXTREN);
            if (!_torch.Ready(now, uint32(dextren.size())))
                return false;
            std::vector<StockadeBazil::CloudSpot> clouds;
            for (StockadeBazil::Cloud const& c : fight.Clouds())
                clouds.push_back({ c.id, XY(c.at), c.radius });
            std::vector<Vec2> at;
            for (Creature* g : dextren)
                at.push_back(XY(g));
            std::optional<TorchPick> const pick = PickTorch(at, clouds);
            if (!pick)
                return false;
            Creature* guard = dextren[pick->guard];
            if (!fight.ClearCloud(pick->cloudId, "torch"))
                return false;
            guard->CastSpell(guard, SPELL_TORCH, true);
            _torch.Use(now);
            fight.Log("hm-torch", Acore::StringFormat("guard={} cloud={} dist={:.1f} dextren-guards={}",
                guard->GetGUID().GetCounter(), pick->cloudId, pick->distanceYd, dextren.size()));
            return true;
        }

        // ---- HM5 the lieutenants ------------------------------------------------------------------------------------

        void CallLieutenants(BazilFight& fight)
        {
            if (_lieutenantsFromMs)
                return;
            _lieutenantsFromMs = fight.ClockMs() ? fight.ClockMs() : 1;
            fight.Say(YELL_LIEUTENANTS);
            fight.Log("hm-lieutenants", Acore::StringFormat("every={}s", Tune::kLieutenantEveryMs / 1000));
        }

        void UpdateLieutenants(BazilFight& fight, uint64 now)
        {
            while (_lieutenantsFromMs && _lieutenantsCalled < kLieutenants.size()
                && now >= LieutenantArrivalMs(_lieutenantsFromMs, uint32(_lieutenantsCalled)))
            {
                if (!_spawned[_lieutenantsCalled])
                    SpawnLieutenant(fight, _lieutenantsCalled, false);
                ++_lieutenantsCalled;
            }

            for (Lieutenant& l : _lieutenants)
            {
                Creature* lt = Get(l.guid);
                if (!l.dead && !Live(lt))
                {
                    l.dead = true;
                    ClearTricks(l);
                    fight.Log("hm-lieutenant-dead", Acore::StringFormat("lt={}", kLieutenants[l.index].key));
                    continue;
                }
                if (l.dead)
                    continue;
                if (l.bashAtMs && now >= l.bashAtMs)
                    TryBash(fight, l, lt, now);
                if (l.barEndsMs && now >= l.barEndsMs)
                    FinishBar(fight, l, lt);
                if (now >= l.nextTrickMs)
                    StartTrick(fight, l, lt, now);
            }
        }

        void SpawnLieutenant(BazilFight& fight, std::size_t index, bool test)
        {
            if (index >= kLieutenants.size() || _spawned[index])
                return;
            _spawned[index] = true;
            LieutenantInfo const& info = kLieutenants[index];
            Position at = FloorAt(StockadeBazil::RioterSpot(8 + uint32(index)), kRioterEntry.z);
            at.SetOrientation(kRioterEntry.o);
            Creature* lt = fight.Summon(info.entry, at, 0, true);
            if (!lt)
            {
                fight.Log("hm-lieutenant-refused", Acore::StringFormat("lt={}", info.key));
                return;
            }
            SetCreatureHealth(lt, Tune::kLieutenantHealth);
            Lieutenant l;
            l.index = index;
            l.guid = lt->GetGUID();
            l.nextTrickMs = fight.ClockMs() + Tune::kTrickFirstMs;
            MakeTricks(l, lt);
            _lieutenants.push_back(std::move(l));
            fight.Log("hm-lieutenant", Acore::StringFormat("lt={} health={} n={} test={}", info.key,
                lt->GetMaxHealth(), _lieutenants.size(), test ? 1 : 0));
        }

        HostageTricks::OutcomeFn OutcomeTo(std::size_t lieutenant) const
        {
            std::shared_ptr<Events> const events = _events;
            return [events, lieutenant](ObjectGuid victim, HostageTricks::Outcome outcome)
            {
                events->trickEnds.push_back({ lieutenant, victim, outcome });
            };
        }

        // Each lieutenant runs his boss's helper with himself as the owner (s7 #8 A, F49) and this mode's numbers.
        void MakeTricks(Lieutenant& l, Creature* lt)
        {
            LieutenantInfo const& info = kLieutenants[l.index];
            std::size_t const slot = _lieutenants.size();
            BossMechanics::SpotBounds const bounds = BazilFloorBounds();
            switch (info.trick)
            {
                case Trick::Execution:
                {
                    HostageTricks::ExecutionSpec s;
                    s.bossKey = info.key;
                    s.within = bounds;
                    s.onEnd = OutcomeTo(slot);
                    s.shieldAbsorb = Tune::kHeadsmanShield;
                    s.interruptImmuneWhileShielded = true;
                    s.channelMs = Tune::kExecutionMs;
                    s.staggerMs = Tune::kStaggerMs;
                    s.runToVictim = true;
                    s.startText = LT_TRICK;
                    s.killText = LT_HEADSMAN_KILL;
                    l.execution = HostageTricks::MakeExecution(lt, s);
                    break;
                }
                case Trick::Gnaw:
                {
                    HostageTricks::GnawSpec s;
                    s.bossKey = info.key;
                    s.within = bounds;
                    s.onEnd = OutcomeTo(slot);
                    s.raisedEntry = NPC_RAISED_RIOTER;
                    s.raisedHealth = Tune::kRaisedHealth;
                    s.gnawMs = Tune::kGnawMs;
                    s.walkSpeedYdPerS = Tune::kRaisedWalkYdPerS;
                    s.ignoreThreat = true;
                    l.gnaw = HostageTricks::MakeGnaw(lt, s);
                    break;
                }
                case Trick::KegSpark:
                {
                    HostageTricks::KegSparkSpec s;
                    s.bossKey = info.key;
                    s.within = bounds;
                    s.onEnd = OutcomeTo(slot);
                    s.kegEntry = NPC_POWDER_KEG;
                    s.sparkEntry = NPC_POWDER_SPARK;
                    s.sparkMs = Tune::kSparkMs;
                    s.stampPct = Tune::kStampPct;
                    s.singedStampPct = Tune::kSingedStampPct;      // D4: Singed is on when it is the larger stamp
                    s.blastRadiusYd = Tune::kKegBlastRadiusYd;
                    s.blastPct = Tune::kKegBlastPct;
                    s.blastWeakened = true;                         // SP HM5: 60% plus Weakened (one aimed blast)
                    s.blastAllPct = 0.f;
                    l.keg = HostageTricks::MakeKegSpark(lt, s);
                    break;
                }
                case Trick::Toss:
                {
                    HostageTricks::GuardTossSpec s;
                    s.bossKey = info.key;
                    s.within = bounds;
                    s.onEnd = OutcomeTo(slot);
                    s.scoopMs = Tune::kScoopMs;
                    s.flightMs = Tune::kFlightMs;
                    s.circleRadiusYd = Tune::kCatchRadiusYd;
                    s.catchPct = Tune::kCatchPct;
                    s.missAllPct = Tune::kDropAllPct;
                    s.walkBackToPile = false;   // a caught guard goes back to his duel (ReAim)
                    s.scoopText = LT_TRICK;
                    l.toss = HostageTricks::MakeGuardToss(lt, s);
                    break;
                }
            }
        }

        void UpdateTricks(Lieutenant& l, uint32 diff)
        {
            if (l.execution)
                l.execution->Update(diff);
            if (l.gnaw)
                l.gnaw->Update(diff);
            if (l.keg)
                l.keg->Update(diff);
            if (l.toss)
                l.toss->Update(diff);
        }

        void ClearTricks(Lieutenant& l)
        {
            if (l.execution)
                l.execution->Clear();
            if (l.gnaw)
                l.gnaw->Clear();
            if (l.keg)
                l.keg->Clear();
            if (l.toss)
                l.toss->Clear();
            l.barEndsMs = 0;
            l.bashAtMs = 0;
            l.victim.Clear();
        }

        bool Busy(Lieutenant const& l) const
        {
            if (l.barEndsMs)
                return true;
            switch (kLieutenants[l.index].trick)
            {
                case Trick::Execution:
                    return l.execution && l.execution->Running();
                case Trick::Toss:
                    return l.toss && l.toss->InFlight();
                default:
                    return false;
            }
        }

        // Rule 43: a guard no other trick, Stalk or mark holds, the nearest to the lieutenant.
        Creature* PickVictim(Creature* lt, uint64 now) const
        {
            std::vector<VictimCandidate> candidates;
            std::vector<Creature*> guards;
            for (GuardInfo const& g : _info)
            {
                Creature* c = Get(g.guid);
                if (!Live(c) || _guards.StateOf(g.guid) != GuardState::Free)
                    continue;
                candidates.push_back({ g.guid.GetRawValue(), lt->GetExactDist2d(c), Held(g.guid, now) });
                guards.push_back(c);
            }
            std::optional<std::size_t> const pick = PickTrickVictim(candidates);
            return pick ? guards[*pick] : nullptr;
        }

        void StartTrick(BazilFight& fight, Lieutenant& l, Creature* lt, uint64 now)
        {
            if (Busy(l) || lt->HasUnitState(UNIT_STATE_CASTING) || lt->HasUnitState(UNIT_STATE_STUNNED))
            {
                l.nextTrickMs = now + Tune::kRetryMs;
                return;
            }
            Creature* victim = PickVictim(lt, now);
            if (!victim)
            {
                l.nextTrickMs = now + Tune::kRetryMs;
                return;
            }
            LieutenantInfo const& info = kLieutenants[l.index];
            bool started = false;
            switch (info.trick)
            {
                case Trick::Execution:
                    started = l.execution && l.execution->Start(victim);
                    break;
                case Trick::Gnaw:
                case Trick::KegSpark:
                {
                    uint32 const bar = info.trick == Trick::Gnaw ? SPELL_RAISE_BAR : SPELL_LIGHT_BAR;
                    started = lt->CastSpell(lt, bar, false) == SPELL_CAST_OK;
                    if (started)
                    {
                        l.barEndsMs = now + Tune::kBarMs;
                        Say(lt, LT_TRICK, victim);
                    }
                    break;
                }
                case Trick::Toss:
                    if (GuardInfo* g = Info(victim->GetGUID()); g && g->rooted)
                    {
                        victim->SetControlled(false, UNIT_STATE_ROOT);    // Lights Out: the toss moves him
                        g->rooted = false;
                    }
                    started = l.toss && l.toss->Throw(victim);
                    break;
            }
            if (!started)
            {
                if (_lightsOut)
                    Root(victim);
                l.nextTrickMs = now + Tune::kRetryMs;
                fight.Log("hm-trick-refused", Acore::StringFormat("lt={} victim={}", info.key,
                    victim->GetGUID().GetCounter()));
                return;
            }
            ++_tricks;
            l.victim = victim->GetGUID();
            l.nextTrickMs = StockadeBazil::NextDue(l.nextTrickMs, Tune::kTrickEveryMs, now);
            // HM4 Targorr's trio: a Shield Bash on this round when their clock allows (one per 60 s per living guard).
            if (!_bashQueued && _bash.Ready(now, uint32(LivingOfTrio(TRIO_TARGORR).size())))
            {
                _bashQueued = true;
                l.bashAtMs = now + Tune::kBashDelayMs;
            }
            fight.Log("hm-trick", Acore::StringFormat("lt={} victim={} trio={} bash={}", info.key,
                victim->GetGUID().GetCounter(), uint32(_guards.TrioOf(victim->GetGUID())), l.bashAtMs ? 1 : 0));
        }

        // The Bottle Man's raise or the Sapper's light, at the end of the bar.
        void FinishBar(BazilFight& fight, Lieutenant& l, Creature* lt)
        {
            l.barEndsMs = 0;
            Creature* victim = Get(l.victim);
            LieutenantInfo const& info = kLieutenants[l.index];
            if (!Live(victim) || _guards.StateOf(l.victim) != GuardState::Free)
            {
                l.victim.Clear();
                fight.Log("hm-trick-victim-gone", Acore::StringFormat("lt={}", info.key));
                return;
            }
            bool done = false;
            if (info.trick == Trick::Gnaw && l.gnaw)
            {
                if (l.gnaw->Raised().size() >= Tune::kRaisedCeiling)
                {
                    l.victim.Clear();
                    fight.Log("hm-raised-ceiling", Acore::StringFormat("raised={} ceiling={}", l.gnaw->Raised().size(),
                        Tune::kRaisedCeiling));
                    return;
                }
                Position const from = RaiseSpot(lt);
                done = l.gnaw->Raise(from, victim) != nullptr;
            }
            else if (info.trick == Trick::KegSpark && l.keg)
            {
                Vec2 const keg = KegSpot(XY(victim));
                Position const kegAt = FloorAt(keg, victim->GetPositionZ());
                Position const sparkFrom = FloorAt(SparkStart(keg), victim->GetPositionZ());
                done = l.keg->Light(victim, kegAt, sparkFrom);
            }
            if (!done)
            {
                l.victim.Clear();
                fight.Log("hm-trick-refused", Acore::StringFormat("lt={} at the bar's end", info.key));
            }
        }

        // "Raises a dead rioter": the latest rioter corpse on the floor, else beside the Bottle Man.
        Position RaiseSpot(Creature* lt)
        {
            if (!_corpseSpots.empty())
            {
                Position const p = _corpseSpots.back();
                _corpseSpots.pop_back();
                return p;
            }
            Vec2 const at = XY(lt);
            float const toward = DungeonKit::Distance(at, kHamhockHallCenter) < 0.1f ? 0.f
                : DungeonKit::BearingTo(at, kHamhockHallCenter);
            return FloorAt(DungeonKit::Advance(at, toward, Tune::kRaiseBesideYd), lt->GetPositionZ());
        }

        // HM4 Shield Bash: the round is stopped when it still can be (a throw in flight is too late).
        void TryBash(BazilFight& fight, Lieutenant& l, Creature* lt, uint64 now)
        {
            l.bashAtMs = 0;
            _bashQueued = false;
            std::vector<Creature*> const targorr = LivingOfTrio(TRIO_TARGORR);
            if (targorr.empty())
                return;
            LieutenantInfo const& info = kLieutenants[l.index];
            bool stopped = false;
            switch (info.trick)
            {
                case Trick::Execution:
                    if (l.execution && l.execution->Running())
                    {
                        l.execution->Stop("shield-bash");
                        stopped = true;
                    }
                    break;
                case Trick::Gnaw:
                case Trick::KegSpark:
                    if (l.barEndsMs)
                    {
                        l.barEndsMs = 0;    // first: the interrupt's OnSpellFailed then finds no bar
                        lt->InterruptNonMeleeSpells(false);
                        l.victim.Clear();
                        stopped = true;
                    }
                    break;
                case Trick::Toss:
                    stopped = l.toss && l.toss->Stop("shield-bash");
                    break;
            }
            if (!stopped)
            {
                fight.Log("hm-bash-late", Acore::StringFormat("lt={}", info.key));
                return;
            }
            Creature* basher = targorr[_bash.Uses() % targorr.size()];
            basher->CastSpell(lt, SPELL_SHIELD_BASH, true);
            _bash.Use(now);
            ++_tricksStopped;
            fight.Log("hm-shield-bash", Acore::StringFormat("guard={} lt={} targorr-guards={} gap={}s",
                basher->GetGUID().GetCounter(), info.key, targorr.size(),
                _bash.GapMs(uint32(targorr.size())) / 1000));
        }

        void OnTrickEnd(BazilFight& fight, TrickEnd const& t)
        {
            if (t.lieutenant >= _lieutenants.size())
                return;
            Lieutenant& l = _lieutenants[t.lieutenant];
            if (l.victim == t.victim)
                l.victim.Clear();
            switch (t.outcome)
            {
                case HostageTricks::Outcome::Saved:
                    ++_tricksSaved;
                    break;
                case HostageTricks::Outcome::VictimDied:
                    ++_tricksLost;
                    break;
                default:
                    break;
            }
            Creature* guard = Get(t.victim);
            if (Live(guard) && t.outcome != HostageTricks::Outcome::VictimDied)
            {
                guard->RemoveAurasDueToSpell(SPELL_CHAINED);    // the Sapper's keg chains him (D4)
                if (kLieutenants[l.index].trick == Trick::Toss)
                {
                    ReAim(guard);
                    if (_lightsOut)
                        Root(guard);
                }
            }
            fight.Log("hm-trick-end", Acore::StringFormat("lt={} victim={} outcome={}", kLieutenants[l.index].key,
                t.victim.GetCounter(), HostageTricks::OutcomeName(t.outcome)));
        }

        // ---- HM6 / HM7 Marzon ---------------------------------------------------------------------------------------

        void CallMarzon(BazilFight& fight)
        {
            if (!_marzon.IsEmpty())
                return;
            Position at = FloorAt(kHamhockHallCenter, StockadeBazil::Tune::kHallFloorZ);
            std::vector<StockadeBazil::Cloud> const clouds = fight.Clouds();
            if (!clouds.empty())
                at = clouds.back().at;
            Creature* marzon = fight.Summon(NPC_MARZON_COPY, at, 0, false);
            if (!marzon)
            {
                _marzon = ObjectGuid::Empty;
                fight.Log("hm-marzon-refused");
                return;
            }
            _marzon = marzon->GetGUID();
            SetCreatureHealth(marzon, Tune::kMarzonHealth);
            marzon->SetReactState(REACT_PASSIVE);
            Hide(marzon);
            _nextStalkMs = fight.ClockMs() + Tune::kStalkFirstMs;
            fight.Say(YELL_MARZON);
            fight.Log("hm-marzon", Acore::StringFormat("health={} at=({:.1f}, {:.1f})", marzon->GetMaxHealth(),
                at.GetPositionX(), at.GetPositionY()));
        }

        // In the smoke: unseen, unselectable, immune (SP: "can only be hit in clear air").
        void Hide(Creature* marzon)
        {
            marzon->CastSpell(marzon, SPELL_MARZON_FADE, true);
            marzon->AddAura(SPELL_MARZON_HIDDEN, marzon);
            marzon->SetUnitFlag(UNIT_FLAG_NOT_SELECTABLE);
            marzon->SetImmuneToPC(true);
            marzon->SetDisplayId(StockadeBazil::kInvisibleDisplay);
            marzon->AttackStop();
            marzon->StopMoving();
        }

        void Show(Creature* marzon)
        {
            marzon->RestoreDisplayId();
            marzon->RemoveAurasDueToSpell(SPELL_MARZON_HIDDEN);
            marzon->RemoveUnitFlag(UNIT_FLAG_NOT_SELECTABLE);
            marzon->SetImmuneToPC(false);
            marzon->CastSpell(marzon, SPELL_MARZON_FADE, true);
        }

        void UpdateMarzon(BazilFight& fight, uint64 now);
        void StartStalk(BazilFight& fight, Creature* marzon, uint64 now);
        void EndStalk(BazilFight& fight, Creature* marzon, char const* why);

        void Escape(BazilFight& fight, Creature* marzon, char const* why)
        {
            if (_marzonGone)
                return;
            _marzonGone = true;
            if (_stalk.Running())
                EndStalk(fight, marzon, "escape");
            if (Live(marzon))
            {
                Say(marzon, MARZON_SAY_ESCAPE);
                // His own summon, so the smoke outlives Bazil's summons at a kill (D6 despawns them after OnEnd).
                if (TempSummon* smoke = marzon->SummonCreature(NPC_CLOUD_STALKER, marzon->GetPosition(),
                    TEMPSUMMON_TIMED_DESPAWN, Tune::kEscapeSmokeMs))
                {
                    smoke->SetReactState(REACT_PASSIVE);
                    smoke->CastSpell(smoke, StockadeBazil::SPELL_SMOKE_CLOUD, true);
                }
                marzon->CastSpell(marzon, SPELL_MARZON_FADE, true);
                marzon->SetUnitFlag(UNIT_FLAG_NOT_SELECTABLE);
                marzon->SetImmuneToPC(true);
                marzon->DespawnOrUnsummon(Ms(Tune::kEscapeMs));
            }
            fight.Log("hm-marzon-escape", Acore::StringFormat("why={} stalks={} broken={}", why, _stalks,
                _stalksBroken));
        }

        // ---- HM8 Lights Out -----------------------------------------------------------------------------------------

        void LightsOut(BazilFight& fight)
        {
            Creature* boss = fight.Boss();
            if (_lightsOut || !boss)
                return;
            _lightsOut = true;
            fight.Say(YELL_LIGHTS_OUT);
            boss->CastSpell(boss, SPELL_SMASH_LAMPS, true);
            if (Creature* smoke = fight.Summon(NPC_ROOM_SMOKE_STALKER, FloorAt(kHamhockHallCenter,
                StockadeBazil::Tune::kHallFloorZ), 0, false))
            {
                smoke->CastSpell(smoke, SPELL_ROOM_SMOKE, true);
                _roomSmoke = smoke->GetGUID();
            }
            DungeonKit::LanternAssignerSpec spec;
            spec.radius = Tune::kLanternRadiusYd;
            spec.litAura = 0;   // the glows are the package's (two radii: SyncGlows)
            spec.tag = kTagLantern;
            spec.configure = [](MechanicRef& ref) { ref.Within(BazilFloorBounds()); };
            _lights.Arm(boss, std::move(spec));
            uint32 lanterns = 0;
            for (GuardInfo& g : _info)
            {
                Creature* guard = Get(g.guid);
                if (!Live(guard) || _guards.StateOf(g.guid) != GuardState::Free)
                    continue;
                if (_lights.AddLantern(boss, guard, LanternRadiusOf(g.trio)))
                    ++lanterns;
                guard->RemoveAurasDueToSpell(StockadeBazil::SPELL_CHOKING);
                g.cloud.Reset();
                g.choking = false;
                if (!InToss(g.guid))
                    Root(guard);    // a guard in the air is rooted when he lands (OnTrickEnd)
            }
            // The guards hold their ground: no free guard walks to Bazil any more (he comes to their lights).
            DungeonKit::GuardRosterSpec roster = _guards.Spec();
            roster.autoEngage = false;
            _guards.Configure(std::move(roster));
            for (GuardInfo const& g : _info)
                if (Creature* guard = Get(g.guid); Live(guard))
                {
                    Say(guard, GUARD_YELL_LANTERNS);
                    break;
                }
            _roomChokeDueMs = fight.ClockMs() + Tune::kRoomChokeTickMs;
            SyncGlows();
            fight.Log("hm-lights-out", Acore::StringFormat("lanterns={} smoke={}", lanterns, _roomSmoke ? 1 : 0));
        }

        // The Brute's open round is on this guard (scooped or in the air).
        bool InToss(ObjectGuid guard) const
        {
            for (Lieutenant const& l : _lieutenants)
                if (kLieutenants[l.index].trick == Trick::Toss && l.victim == guard)
                    return true;
            return false;
        }

        void Root(Creature* guard)
        {
            GuardInfo* g = Info(guard->GetGUID());
            if (!g || g->rooted || !Live(guard))
                return;
            guard->StopMoving();
            guard->SetControlled(true, UNIT_STATE_ROOT);
            g->rooted = true;
        }

        // Each usable lantern wears its glow (5 yd, Dextren's trio 8 yd); a dark or dead one none.
        void SyncGlows()
        {
            for (GuardInfo& g : _info)
            {
                Creature* guard = Get(g.guid);
                if (!Live(guard))
                    continue;
                uint32 const glow = g.trio == TRIO_DEXTREN ? SPELL_LANTERN_LIGHT_WIDE : SPELL_LANTERN_LIGHT;
                bool const lit = _lights.Usable(g.guid);
                if (lit && !guard->HasAura(glow))
                    guard->AddAura(glow, guard);
                else if (!lit && guard->HasAura(glow))
                    guard->RemoveAurasDueToSpell(glow);
                g.glowing = lit;
            }
        }

        // A rooted guard with no duel hits Bazil only when the tank brings him into reach.
        void HoldGround(BazilFight& fight)
        {
            Creature* boss = fight.Boss();
            if (!Live(boss))
                return;
            for (GuardInfo const& g : _info)
            {
                Creature* guard = Get(g.guid);
                if (!Live(guard) || _guards.Dueling(g.guid) || _guards.StateOf(g.guid) != GuardState::Free)
                    continue;
                bool const near = guard->GetExactDist2d(boss) <= Tune::kHoldReachYd + guard->GetCombatReach()
                    + boss->GetCombatReach();
                if (near && guard->GetVictim() != boss)
                    _guards.Fight(guard, boss);
            }
        }

        // 20% Nature every 2 s to a player in the dark (D6's clouds tick there themselves).
        void RoomChoke(BazilFight& fight)
        {
            Creature* boss = fight.Boss();
            if (!boss)
                return;
            GuidSet dark;
            for (Player* p : fight.FightPlayers())
                if (fight.InSmoke(p->GetPosition()) && !fight.InCloud(p->GetPosition()))
                    dark.insert(p->GetGUID());
            if (dark.empty())
                return;
            DungeonKit::RegistryHitSpec hit;
            hit.pct = Tune::kRoomChokePct;
            hit.tankPct = Tune::kRoomChokePct;
            hit.school = SPELL_SCHOOL_NATURE;
            hit.spellId = SPELL_ROOM_CHOKE;
            hit.weakened = false;       // lingering (SP HM8 "None")
            hit.tag = kTagRoomChoke;
            DungeonKit::RegistryHit(boss, dark, hit);
            fight.Log("hm-room-choke", Acore::StringFormat("players={} pct={:.0f}", dark.size(), Tune::kRoomChokePct));
        }

        BazilFight& _fight;
        Map* _map = nullptr;
        ObjectGuid _boss;
        DungeonKit::GuardRoster _guards;
        DungeonKit::LanternAssigner _lights;
        std::vector<GuardInfo> _info;
        std::vector<Lieutenant> _lieutenants;
        PerkClock _bash;
        PerkClock _torch;
        PerkClock _bombs;
        std::shared_ptr<Events> _events;
        std::unordered_map<ObjectGuid, Position> _seenRioters;
        std::deque<Position> _corpseSpots;
        std::set<std::pair<uint64, uint64>> _lastSecondsSaid;     // (guard, the duel's start): line 61 said
        StalkWindow _stalk;
        ObjectGuid _stalkGuard;
        ObjectGuid _marzon;
        ObjectGuid _roomSmoke;
        uint64 _streamDueMs = 0;
        uint64 _bombDueMs = 0;
        uint64 _lieutenantsFromMs = 0;
        uint64 _nextStalkMs = 0;
        uint64 _roomChokeDueMs = 0;
        uint64 _lastGuardLineMs = 0;
        std::size_t _lieutenantsCalled = 0;
        std::array<bool, kLieutenants.size()> _spawned{};
        uint32 _pollMs = 0;
        uint32 _streamCount = 0;
        uint32 _bombThrower = 0;
        uint32 _duels = 0;
        uint32 _loose = 0;
        uint32 _tricks = 0;
        uint32 _tricksSaved = 0;
        uint32 _tricksLost = 0;
        uint32 _tricksStopped = 0;
        uint32 _stalks = 0;
        uint32 _stalksBroken = 0;
        uint32 _pins = 0;
        uint32 _guardMarks = 0;
        uint32 _guardMarksSoaked = 0;
        uint32 _guardMarksLost = 0;
        uint32 _darkened = 0;
        uint32 _flurryDarkened = 0;
        uint32 _guardsChoked = 0;
        bool _engaged = false;
        bool _bashQueued = false;
        bool _streamCeilingLogged = false;
        bool _stalkResolved = false;
        bool _marzonGone = false;
        bool _lightsOut = false;
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Marzon the Silent Blade (301534): passive, no threat table of his own; the package moves and shows him. His
    // DamageTaken credits the group's damage to the Stalk (DungeonKit::DamageLedger counts players and what they
    // control only, so the guards' 190 a second on a pinned Marzon never breaks a Stalk) and holds him at 1 health
    // (LethalGuard): at 0 he escapes (s7 #25 A).
    // ----------------------------------------------------------------------------------------------------------------
    struct npc_stockade_marzon_rework : public ScriptedAI
    {
        explicit npc_stockade_marzon_rework(Creature* creature) : ScriptedAI(creature),
            _ledger(Ms(Tune::kStalkMs))
        {
            me->SetReactState(REACT_PASSIVE);
        }

        void Reset() override
        {
            _lethal.Reset();
            _ledger.Clear();
            _credited = 0;
            _escape = false;
        }

        void AttackStart(Unit* /*who*/) override { }
        void MoveInLineOfSight(Unit* /*who*/) override { }
        void EnterEvadeMode(EvadeReason /*why*/) override { }   // the package despawns him with the fight

        void DamageTaken(Unit* who, uint32& damage, DamageEffectType /*type*/, SpellSchoolMask /*mask*/) override
        {
            _lethal.Intercept(me, damage, [this]() { _escape = true; });
            if (who && damage && _ledger.Record(who, damage))
                _credited += damage;
        }

        void UpdateAI(uint32 /*diff*/) override
        {
            StockadeRework::NoAssist(me);
        }

        // The group's damage since the last call.
        uint32 TakeCredited()
        {
            uint32 const out = _credited;
            _credited = 0;
            return out;
        }

        bool EscapeWanted() const { return _escape; }

    private:
        DungeonKit::LethalGuard _lethal;
        DungeonKit::DamageLedger _ledger;
        uint32 _credited = 0;
        bool _escape = false;
    };

    npc_stockade_marzon_rework* MarzonAI(Creature* marzon)
    {
        return Live(marzon) && marzon->IsAIEnabled ? dynamic_cast<npc_stockade_marzon_rework*>(marzon->AI())
            : nullptr;
    }

    void StormTheRoom::UpdateMarzon(BazilFight& fight, uint64 now)
    {
        if (_marzon.IsEmpty() || _marzonGone)
            return;
        Creature* marzon = Get(_marzon);
        npc_stockade_marzon_rework* ai = MarzonAI(marzon);
        if (!ai)
        {
            _marzonGone = true;
            if (_stalk.Running())
                EndStalk(fight, nullptr, "gone");
            return;
        }
        if (ai->EscapeWanted())
        {
            Escape(fight, marzon, "zero-health");
            return;
        }
        uint32 const credited = ai->TakeCredited();
        if (!_stalk.Running())
        {
            if (now >= _nextStalkMs)
                StartStalk(fight, marzon, now);
            return;
        }
        _stalk.Add(now, credited);
        Creature* guard = Get(_stalkGuard);
        if (!_stalkResolved)
        {
            if (_stalk.Broken())
            {
                _stalkResolved = true;
                ++_stalksBroken;
                if (Live(guard))
                    guard->RemoveAurasDueToSpell(SPELL_STALKED);
                fight.Log("hm-stalk-broken", Acore::StringFormat("guard={} dealt={} in={}ms pinned={}",
                    _stalkGuard.GetCounter(), _stalk.Dealt(), now - _stalk.StartMs(), _stalk.Pinned() ? 1 : 0));
            }
            else if (!Live(guard))
            {
                _stalkResolved = true;
                fight.Log("hm-stalk-guard-gone", Acore::StringFormat("guard={} dealt={}", _stalkGuard.GetCounter(),
                    _stalk.Dealt()));
            }
            else if (_stalk.GuardDies(now))
            {
                _stalkResolved = true;
                marzon->CastSpell(guard, SPELL_STALK_STRIKE, true);
                KillGuard(marzon, guard);
                fight.Log("hm-stalk-lost", Acore::StringFormat("guard={} dealt={} of {}", _stalkGuard.GetCounter(),
                    _stalk.Dealt(), Tune::kStalkWindow));
            }
        }
        bool const pinHeld = _stalk.Pinned() && now < _stalk.StartMs() + Tune::kStalkMs + Tune::kPinExtraMs;
        if (_stalkResolved && !pinHeld)
            EndStalk(fight, marzon, "decided");
    }

    void StormTheRoom::StartStalk(BazilFight& fight, Creature* marzon, uint64 now)
    {
        std::vector<StalkCandidate> candidates;
        std::vector<Creature*> guards;
        for (GuardInfo const& g : _info)
        {
            Creature* c = Get(g.guid);
            if (!Live(c) || _guards.StateOf(g.guid) != GuardState::Free)
                continue;
            candidates.push_back({ g.guid.GetRawValue(), !fight.InSmoke(c->GetPosition()), Held(g.guid, now),
                g.lastStalkedMs });
            guards.push_back(c);
        }
        std::optional<std::size_t> const pick = PickStalkGuard(candidates);
        if (!pick)
        {
            _nextStalkMs = now + Tune::kStalkRetryMs;
            fight.Log("hm-stalk-waits", Acore::StringFormat("guards={} (none in clear air)", candidates.size()));
            return;
        }
        Creature* guard = guards[*pick];
        uint32 idle = 0;
        for (ObjectGuid const& g : _guards.IdleFree())
            if (Live(Get(g)))
                ++idle;
        bool const pinned = PinnedAtStart(idle);
        Position const at = FloorAt(MarzonSpot(XY(guard)), guard->GetPositionZ());
        marzon->NearTeleportTo(at.GetPositionX(), at.GetPositionY(), at.GetPositionZ(),
            DungeonKit::BearingTo(XY(at), XY(guard)));
        Show(marzon);
        if (Aura* stalked = marzon->AddAura(SPELL_STALKED, guard))
        {
            stalked->SetMaxDuration(int32(Tune::kStalkMs));
            stalked->SetDuration(int32(Tune::kStalkMs));
        }
        _stalk.Start(now, pinned);
        _stalkGuard = guard->GetGUID();
        _stalkResolved = false;
        if (GuardInfo* info = Info(_stalkGuard))
            info->lastStalkedMs = now ? now : 1;
        ++_stalks;
        _nextStalkMs = std::max<uint64>(_nextStalkMs, now) + Tune::kStalkEveryMs;
        if (pinned)
        {
            ++_pins;
            if (Aura* pin = marzon->AddAura(SPELL_PINNED, marzon))
            {
                pin->SetMaxDuration(int32(Tune::kStalkMs + Tune::kPinExtraMs));
                pin->SetDuration(int32(Tune::kStalkMs + Tune::kPinExtraMs));
            }
            _guards.ShieldFrom(marzon->GetGUID());
            bool said = false;
            for (ObjectGuid const& g : _guards.IdleFree())
                if (Creature* c = Get(g); Live(c))
                {
                    _guards.Fight(c, marzon);
                    if (!said)
                        Say(c, GUARD_YELL_PINNED);
                    said = true;
                }
        }
        fight.Log("hm-stalk", Acore::StringFormat("n={} guard={} trio={} idle-free={} pinned={} at=({:.1f}, {:.1f})",
            _stalks, _stalkGuard.GetCounter(), uint32(_guards.TrioOf(_stalkGuard)), idle, pinned ? 1 : 0,
            at.GetPositionX(), at.GetPositionY()));
    }

    // Back into the smoke: the Pin's traces off, the guards on him back to Bazil.
    void StormTheRoom::EndStalk(BazilFight& fight, Creature* marzon, char const* why)
    {
        bool const wasPinned = _stalk.Pinned();
        _stalk.End();
        if (Creature* guard = Get(_stalkGuard); Live(guard))
            guard->RemoveAurasDueToSpell(SPELL_STALKED);
        _stalkGuard.Clear();
        _stalkResolved = false;
        if (marzon && marzon->IsInWorld())
        {
            marzon->RemoveAurasDueToSpell(SPELL_PINNED);
            if (wasPinned)
                _guards.UnshieldFrom(marzon->GetGUID());
            if (Live(marzon) && !_marzonGone)
            {
                std::vector<StockadeBazil::Cloud> const clouds = fight.Clouds();
                if (!clouds.empty())
                {
                    Position const& c = clouds.back().at;
                    marzon->NearTeleportTo(c.GetPositionX(), c.GetPositionY(), c.GetPositionZ(),
                        marzon->GetOrientation());
                }
                Hide(marzon);
            }
            if (wasPinned)
                for (GuardInfo const& g : _info)
                    if (Creature* guard = Get(g.guid); Live(guard) && guard->GetVictim() == marzon)
                        ReAim(guard);
        }
        fight.Log("hm-stalk-end", Acore::StringFormat("why={} pinned={}", why, wasPinned ? 1 : 0));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The lieutenants (301529-301532): ordinary threat and melee; the package runs their tricks from Bazil's tick. A
    // failed spell (the Headsman's channel kicked after the break, a bar cut short) goes to the running package.
    // ----------------------------------------------------------------------------------------------------------------
    StormTheRoom* PackageOf(Creature* summon)
    {
        TempSummon* temp = summon ? summon->ToTempSummon() : nullptr;
        if (!temp)
            return nullptr;
        std::lock_guard<std::mutex> guard(RunningLock());
        auto it = Running().find(temp->GetSummonerGUID().GetRawValue());
        return it == Running().end() ? nullptr : it->second;
    }

    struct npc_stockade_lieutenant : public ScriptedAI
    {
        explicit npc_stockade_lieutenant(Creature* creature) : ScriptedAI(creature) { }

        void Reset() override { }

        void OnSpellFailed(SpellInfo const* spell) override
        {
            if (!spell)
                return;
            if (StormTheRoom* package = PackageOf(me))
                package->OnLieutenantSpellFailed(me->GetGUID(), spell->Id);
        }

        void UpdateAI(uint32 /*diff*/) override
        {
            StockadeRework::NoAssist(me);
            if (!UpdateVictim())
                return;
            if (me->HasUnitState(UNIT_STATE_CASTING))
                return;
            DoMeleeAttackIfReady();
        }
    };

    // ----------------------------------------------------------------------------------------------------------------
    // `.dbtest stockade stormroom <subcommand>`
    // ----------------------------------------------------------------------------------------------------------------

    StormTheRoom* RunningPackage(ChatHandler* handler, Creature** bossOut = nullptr)
    {
        Creature* boss = StockadeTest::FindBoss(handler, NPC_BAZIL);
        if (!boss)
            return nullptr;
        if (bossOut)
            *bossOut = boss;
        std::lock_guard<std::mutex> guard(RunningLock());
        auto it = Running().find(boss->GetGUID().GetRawValue());
        return it == Running().end() ? nullptr : it->second;
    }

    StormTheRoom* RequirePackage(ChatHandler* handler)
    {
        StormTheRoom* package = RunningPackage(handler);
        if (!package)
            handler->SendErrorMessage("{}", "Storm the Room is not running (an armed heroic pull of Bazil Thredd: "
                "`.dbtest stockade hardmode arm`, then pull him).");
        return package;
    }

    bool Report(ChatHandler* handler, std::string const& error, char const* what)
    {
        if (!error.empty())
        {
            handler->SendErrorMessage("{}", error);
            return false;
        }
        handler->PSendSysMessage("stormroom: {}.", what);
        return true;
    }

    bool HandleState(ChatHandler* handler)
    {
        if (!StockadeTest::RequireStockade(handler))
            return false;
        Creature* boss = nullptr;
        StormTheRoom* package = RunningPackage(handler, &boss);
        if (!boss)
            return false;
        InstanceScript* instance = boss->GetInstanceScript();
        handler->PSendSysMessage("stormroom: registered={} flag={} verdict={} armed={} heroic={} rescued={}",
            StockadeBazil::BazilHardModeRegistered() ? 1 : 0, instance ? instance->GetData(DATA_HARD_MODE) : 0,
            instance ? instance->GetData(DATA_HARD_MODE_VERDICT) : 0, IsHardModeArmed(instance) ? 1 : 0,
            DungeonKit::IsHeroicMap(boss) ? 1 : 0, RescuedCountOf(instance));
        handler->PSendSysMessage("{}", package ? package->Describe()
            : std::string("stormroom: no package running (an armed heroic pull builds one)"));
        return true;
    }

    bool HandleRioter(ChatHandler* handler)
    {
        StormTheRoom* package = RequirePackage(handler);
        return package && Report(handler, package->TestRioter(), "a stream rioter through the door (HM1)");
    }

    // `.dbtest stockade stormroom lieutenant [headsman|bottleman|sapper|brute]` (default: the next in order).
    bool HandleLieutenant(ChatHandler* handler, Optional<std::string> which)
    {
        StormTheRoom* package = RequirePackage(handler);
        if (!package)
            return false;
        std::optional<std::size_t> index;
        if (which)
        {
            for (std::size_t i = 0; i < kLieutenants.size(); ++i)
                if (*which == kLieutenants[i].key)
                    index = i;
            if (!index)
            {
                handler->SendErrorMessage("{}", "Unknown lieutenant: headsman, bottleman, sapper or brute.");
                return false;
            }
        }
        return Report(handler, package->TestLieutenant(index), "a lieutenant through the door (HM5)");
    }

    bool HandleTrick(ChatHandler* handler)
    {
        StormTheRoom* package = RequirePackage(handler);
        return package && Report(handler, package->TestTricks(), "every living lieutenant's trick now (HM5)");
    }

    bool HandleMarzon(ChatHandler* handler)
    {
        StormTheRoom* package = RequirePackage(handler);
        return package && Report(handler, package->TestMarzon(), "Marzon out of the smoke (HM6)");
    }

    bool HandleStalk(ChatHandler* handler)
    {
        StormTheRoom* package = RequirePackage(handler);
        return package && Report(handler, package->TestStalk(), "a Stalk now (HM6 / HM7)");
    }

    bool HandleLightsOut(ChatHandler* handler)
    {
        StormTheRoom* package = RequirePackage(handler);
        return package && Report(handler, package->TestLightsOut(), "Lights Out (HM8)");
    }

    bool HandleTorch(ChatHandler* handler)
    {
        StormTheRoom* package = RequirePackage(handler);
        return package && Report(handler, package->TestTorch(), "a torch on the nearest cloud (HM4)");
    }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "state",      HandleState,      SEC_GAMEMASTER, Console::No },
            { "rioter",     HandleRioter,     SEC_GAMEMASTER, Console::No },
            { "lieutenant", HandleLieutenant, SEC_GAMEMASTER, Console::No },
            { "trick",      HandleTrick,      SEC_GAMEMASTER, Console::No },
            { "marzon",     HandleMarzon,     SEC_GAMEMASTER, Console::No },
            { "stalk",      HandleStalk,      SEC_GAMEMASTER, Console::No },
            { "lightsout",  HandleLightsOut,  SEC_GAMEMASTER, Console::No },
            { "torch",      HandleTorch,      SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_bazil_hard_mode()
{
    // The package for every armed pull (D6 asks only on heroic with the saved flag; checked again here).
    StockadeBazil::RegisterBazilHardMode([](BazilFight& fight) -> std::unique_ptr<BazilHardMode>
    {
        Creature* boss = fight.Boss();
        InstanceScript* instance = fight.Instance();
        if (!boss || !DungeonKit::IsHeroicMap(boss) || !instance || !instance->GetData(DATA_HARD_MODE))
            return nullptr;
        return std::make_unique<StormTheRoom>(fight);
    });
    RegisterDungeonReworkCreatureAI(npc_stockade_lieutenant, StockadeRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_stockade_marzon_rework, StockadeRework::kInstanceScriptName);
    StockadeTest::RegisterBoss(kKey, TestCommands());
}
