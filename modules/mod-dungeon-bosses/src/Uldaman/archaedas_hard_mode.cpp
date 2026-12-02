/*
 * mod-dungeon-bosses, Uldaman D9H: The Makers' Lights, Archaedas's heroic hard mode (SP 2525-2574, Build spec
 * 2602-2686 HM1 to HM4; rulings 32, 33, 37; handoff sections 3.5 row D9H and 3.7). The package D9 builds at an armed
 * pull (ArchaedasFight.h: RegisterArchaedasHardMode from this AddSC_; boss_archaedas_rework.cpp is never edited). The
 * pure rules and numbers are ArchaedasHardModeLogic.h (UldamanMakers); the Infusion and the hammers are D3's Makers'
 * Lights helpers (MakersLights.h) with Archaedas as the owner; the Wall of Stone is KT-U's two-colored walls
 * (DungeonKitFronts.h WallSequence::colors).
 *
 * Arming (read only here, never set): Ironaya's Keeper's Conduit killed before a Judgment shield breaks latches the
 * pull, her death commits DATA_HARD_MODE (S0, D3; bots never do it), D9 asks this package's factory at his heroic pull
 * with the flag. D9 then sends the armed verdict (the instance lights the loot bit at the pull, never at his death),
 * sets 1,066,667 health, yells line 6 and runs Mode::HardMode (twice heroic's marchers: 6 from the pull, two more at
 * every 20%, no cap, so each color's half is heroic's count: ruling 37, user decision 2 A). One log line on arming
 * ("uldaman-build archaedas hardmode ...").
 *
 *   HM1  Infusion returns: every player is Holy or Arcane at the pull (2 / 3, the tank and the healer apart),
 *        reshuffled every 40 s with line 7; the colors hold through the Wall of Stone.
 *   HM2  colored marchers: each statue D9 wakes marches in Holy or Arcane (a glow and a ring), the colors in turn
 *        within a wake from a random first. Its lane hits whoever does not wear its color (ConfigureLane:
 *        Eligible{its aura, maxStacks 0}, drawn in its color, tag 120); the first player of its color to reach it
 *        stops it (OnMarcherTouched: D9 turns it back to stone where it stands). Shatterpoints only between two
 *        colors (ShatterAllowed). The Guardians and the Warders stay colorless.
 *   HM3  Hammers of the Makers: every 20 s from 15 s on a random player's spot, the tank included, the colors in
 *        turn: 8 yd, 3 s, its color splits 100%, the other color 45% and Weakened, unsoaked 40% to everyone (lines 8 /
 *        9). On top of Tremor (ruling 33): no bar of his own, so a hammer never waits for or delays his casts
 *        (HammerSpec castSpell 0, fallOverOwnerCast). Stops at 25%.
 *   HM4  the Wall of Stone at 25% (yell 10): every 8 s a wall of earthen (wall stalkers 301256 wearing the colored
 *        rings) sweeps the chamber from one side, then from the other: two LineFronts with complementary gaps, the
 *        Holy segments safe for Holy and the Arcane ones for Arcane, the other color's segments 80% and a knockback
 *        forward that never leaves the floor. The segments stand on the start line 3 s before the wall rolls. A
 *        player with no color yet (a battle rez, until the Infusion's next beat) is hit by the whole wall.
 *
 * Cleanup (RB-1): OnEnd (first in D9's cleanup: a wipe, an evade or his death) clears the Infusion, the hammers, the
 * walls and their carriers, the queued knockbacks, every marcher's glow and ring; D9's summons.DespawnAll catches
 * anything left. Nothing is saved: a reload resets him and the next armed pull builds a new package.
 *
 * `.dbtest uldaman makers state|reshuffle|hammer [holy|arcane]|wall`.
 *
 * Mirrored code (AGENTS.md credit rule): none. The package shape follows this module's Gnomeregan
 * thermaplugg_hard_mode.cpp (our code); the knockback queue follows D9's lane knockback (this build).
 */

#include "ArchaedasFight.h"
#include "ArchaedasHardModeLogic.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "CreatureAI.h"
#include "DungeonKit.h"
#include "DungeonKitFronts.h"
#include "DungeonKitRingLogic.h"
#include "InstanceScript.h"
#include "MakersLights.h"
#include "Map.h"
#include "MechanicDescriptor.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "Random.h"
#include "SharedDefines.h"
#include "StringFormat.h"
#include "UldamanKit.h"
#include "UldamanRework.h"
#include "UldamanTestCommand.h"
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

using namespace Acore::ChatCommands;
using namespace UldamanRework;
using namespace UldamanMakers;
using BossMechanics::MechanicRef;
using MakersLights::Color;
using MakersLights::ColorName;
using UldamanArchaedas::ArchaedasFight;
using UldamanArchaedas::ArchaedasHardMode;

namespace
{
    char constexpr kKey[] = "makers";

    void LogMakers(char const* mechanic, std::string const& detail = {})
    {
        DungeonKit::LogMechanic(kLogDungeon, kKey, mechanic, detail);
    }

    bool Counts(Player const* player)
    {
        return player && player->IsInWorld() && player->IsAlive() && !player->IsGameMaster();
    }

    Color Coin()
    {
        return urand(0, 1) ? Color::Holy : Color::Arcane;
    }

    BossMechanics::Color MarkerColor(Color c)
    {
        switch (MakersLights::MarkerOf(c))
        {
            case MakersLights::Marker::White:
                return BossMechanics::Color::White;
            case MakersLights::Marker::Purple:
                return BossMechanics::Color::Purple;
            case MakersLights::Marker::Yellow:
            default:
                return BossMechanics::Color::Yellow;
        }
    }

    // A wall hit's knockback, queued from the registry's hit (rule 11: never acted on inside its callback).
    struct QueuedKnock
    {
        ObjectGuid player;
        float facing = 0.f;
    };

    class MakersLightsPackage;

    // `.dbtest uldaman makers` finds the running package by Archaedas's guid (map threads register, the command
    // reads: one lock; the Gnomeregan precedent).
    std::mutex& RunningLock()
    {
        static std::mutex lock;
        return lock;
    }

    std::unordered_map<uint64, MakersLightsPackage*>& Running()
    {
        static std::unordered_map<uint64, MakersLightsPackage*> running;
        return running;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The package: one per armed pull (D9 owns it and destroys it after OnEnd)
    // ----------------------------------------------------------------------------------------------------------------
    class MakersLightsPackage final : public ArchaedasHardMode
    {
    public:
        explicit MakersLightsPackage(ArchaedasFight& fight)
            : _fight(fight), _bounds(ArchaedasFloorBounds())
        {
            if (Creature* boss = fight.Boss())
                _boss = boss->GetGUID();
            std::lock_guard<std::mutex> guard(RunningLock());
            Running()[_boss.GetRawValue()] = this;
        }

        ~MakersLightsPackage() override
        {
            Unregister();
        }

        // ---- the hooks ----------------------------------------------------------------------------------------------

        void OnEngage(ArchaedasFight& fight) override
        {
            Creature* boss = fight.Boss();
            if (!boss)
                return;
            MakersLights::InfusionSpec infusion;
            infusion.reshuffleText = EMOTE_RESHUFFLE;
            infusion.bossKey = kKey;
            _infusion = MakersLights::MakeInfusionFrame(boss, infusion);

            MakersLights::HammerSpec hammer;
            hammer.castSpell = 0;                   // ruling 33: on top of Tremor, never a bar that waits or delays
            hammer.fallOverOwnerCast = true;
            hammer.castMs = Tune::kHammerCastMs;
            hammer.radius = Tune::kHammerRadiusYd;
            hammer.soakPct = Tune::kHammerSoakPct;
            hammer.otherColorPct = Tune::kHammerOtherColorPct;
            hammer.unsoakedPct = Tune::kHammerUnsoakedPct;
            hammer.weakenOtherColor = true;
            hammer.holyText = EMOTE_HAMMER_HOLY;
            hammer.arcaneText = EMOTE_HAMMER_ARCANE;
            hammer.bossKey = kKey;
            hammer.within = _bounds;
            hammer.soakTag = TAG_HM_HAMMER;
            hammer.zoneTag = TAG_HM_WRONG_COLOR;
            _hammer = MakersLights::MakeMakersHammer(boss, *_infusion, hammer);

            std::vector<Player*> const players = fight.FightPlayers();
            _infusion->Assign(players);
            uint64 const now = fight.ClockMs();
            _reshuffleDueMs = now + Tune::kReshuffleEveryMs;
            _hammerDueMs = now + Tune::kHammerFirstMs;
            _hammerFirst = Coin();
            _engaged = true;
            fight.Log("hardmode", Acore::StringFormat("armed health={} players={} per-wake={} hammers={}s/{}s wall={}%",
                boss->GetMaxHealth(), players.size(), fight.MarchersPerWakeNow(), Tune::kHammerFirstMs / 1000,
                Tune::kHammerEveryMs / 1000, uint32(Tune::kWallPct)));
        }

        void OnUpdate(ArchaedasFight& fight, uint32 diff) override
        {
            Creature* boss = fight.Boss();
            if (!_engaged || !boss)
                return;
            FlushKnocks(boss);
            if (_infusion)
                _infusion->Update(diff);
            if (_hammer)
                _hammer->Update(diff);
            _fronts.Update(boss, diff);

            uint64 const now = fight.ClockMs();
            if (now >= _reshuffleDueMs)
            {
                _reshuffleDueMs = UldamanArchaedas::NextDue(_reshuffleDueMs, Tune::kReshuffleEveryMs, now);
                if (!_wall || Tune::kReshuffleInWall)
                    Reshuffle(fight, "timer");
            }
            if (now >= _hammerDueMs && HammersRun(boss->GetHealthPct(), _wall))
            {
                if (DropHammer(fight, std::nullopt, nullptr, "timer"))
                    _hammerDueMs = UldamanArchaedas::NextDue(_hammerDueMs, Tune::kHammerEveryMs, now);
                else
                    _hammerDueMs = now + Tune::kHammerRetryMs;
            }
            if (_wall && now >= _wallDueMs)
            {
                RaiseWall(fight, "timer");
                _wallDueMs = UldamanArchaedas::NextDue(_wallDueMs, Tune::kWallEveryMs, now);
            }
        }

        std::vector<float> HealthThresholds() const override
        {
            return { Tune::kWallPct };
        }

        void OnHealthPct(ArchaedasFight& fight, float pct) override
        {
            if (pct <= Tune::kWallPct)
                StartFinale(fight, "25%");
        }

        // HM2: the statue's color, the colors in turn within a wake (one wake's statues wake in one tick).
        void OnMarcherWoken(ArchaedasFight& fight, Creature* marcher) override
        {
            if (!marcher)
                return;
            uint64 const now = fight.ClockMs();
            if (!_wakeSeen || now != _wakeAtMs)
            {
                _wakeSeen = true;
                _wakeAtMs = now;
                _wakeIndex = 0;
                _wakeFirst = Coin();
            }
            Color const color = MarcherColorFor(_wakeIndex++, _wakeFirst);
            _colors[marcher->GetGUID()] = color;
            if (Creature* boss = fight.Boss())
            {
                boss->AddAura(GlowOf(color), marcher);
                boss->AddAura(RingOf(color), marcher);
            }
            ++_colored;
        }

        // HM2: inside the lane's registering statement: its own color is safe, drawn in its color, the hard mode tag.
        void ConfigureLane(ArchaedasFight& /*fight*/, Creature* marcher, MechanicRef& lane) override
        {
            Color const color = ColorOfMarcher(marcher ? marcher->GetGUID() : ObjectGuid::Empty);
            if (color == Color::None)
                return;     // never colored (cannot happen: OnMarcherWoken comes first): D9's plain lane
            BossMechanics::Eligibility hit;
            hit.auraSpell = LaneSafeAura(color);
            hit.maxStacks = 0;
            hit.playersOnly = true;     // a pet carries no color
            lane.Eligible(hit).Color(MarkerColor(color)).Tag(TAG_HM_LANE);
        }

        bool ShatterAllowed(ArchaedasFight& /*fight*/, ObjectGuid a, ObjectGuid b) override
        {
            return ShatterColorsAllowed(ColorOfMarcher(a), ColorOfMarcher(b));
        }

        void OnMarcherGone(ArchaedasFight& fight, ObjectGuid marcher, char const* /*why*/) override
        {
            auto it = _colors.find(marcher);
            if (it == _colors.end())
                return;
            Strip(fight.Boss(), marcher, it->second);
            _colors.erase(it);
        }

        // HM2: the first player of its color to reach it stops it (D9 turns it back to stone where it stands).
        bool OnMarcherTouched(ArchaedasFight& /*fight*/, Creature* marcher, Player* player) override
        {
            if (!marcher || !Counts(player) || !_infusion)
                return false;
            Color const color = ColorOfMarcher(marcher->GetGUID());
            Color const own = _infusion->ColorOf(player);
            if (!OwnColorStops(color, own))
                return false;
            ++_stopped;
            LogMakers("marcher-stopped", Acore::StringFormat("color={} player={} stopped={}", ColorName(color),
                player->GetName(), _stopped));
            return true;
        }

        void OnEnd(ArchaedasFight& fight, bool won) override
        {
            Creature* boss = fight.Boss();
            if (_infusion && _hammer)
                LogMakers("end", Acore::StringFormat("won={} colored={} stopped={} hammers={} walls={} knocks={} | {} "
                    "| {}", won ? 1 : 0, _colored, _stopped, _hammers, _walls, _knocked, _infusion->Describe(),
                    _hammer->Describe()));
            if (_hammer)
                _hammer->Clear();
            _hammer.reset();
            if (_infusion)
                _infusion->Clear();
            _infusion.reset();
            if (boss)
                _fronts.Clear(boss);
            _knocks->clear();
            for (auto const& [guid, color] : _colors)
                Strip(boss, guid, color);
            _colors.clear();
            _engaged = false;
            _wall = false;
            Unregister();
        }

        // SP Bots: the wall's earthen and the hammers' discs are never targets (the shapes are registry kinds).
        void DescribeExtra(ArchaedasFight& /*fight*/, BossMechanics::Descriptor& d) override
        {
            d.ignores.emplace_back(uint32(NPC_WALL_STALKER));
            d.ignores.emplace_back(uint32(NPC_RUNE_STALKER));
        }

        std::string Describe() const override
        {
            uint32 holy = 0;
            uint32 arcane = 0;
            for (auto const& [guid, color] : _colors)
                ++(color == Color::Holy ? holy : arcane);
            return Acore::StringFormat("makers marchers holy={} arcane={} colored={} stopped={} hammers={} walls={} "
                "wall={} knocks={}{}{}", holy, arcane, _colored, _stopped, _hammers, _walls, _wall ? 1 : 0, _knocked,
                _infusion ? " | " + _infusion->Describe() : std::string(),
                _hammer ? " | " + _hammer->Describe() : std::string());
        }

        // ---- `.dbtest uldaman makers` -------------------------------------------------------------------------------

        std::string TestReshuffle()
        {
            if (!_engaged)
                return "The hard mode is not running.";
            Reshuffle(_fight, "gm");
            return {};
        }

        std::string TestHammer(std::optional<Color> color, Player* target)
        {
            if (!_engaged)
                return "The hard mode is not running.";
            if (!DropHammer(_fight, color, Counts(target) ? target : nullptr, "gm"))
                return "Refused (one of that color in flight, or nobody in his chamber).";
            return {};
        }

        std::string TestWall()
        {
            if (!_engaged)
                return "The hard mode is not running.";
            if (!_wall)
                StartFinale(_fight, "gm");
            else
                RaiseWall(_fight, "gm");
            return {};
        }

    private:
        Color ColorOfMarcher(ObjectGuid guid) const
        {
            auto it = _colors.find(guid);
            return it == _colors.end() ? Color::None : it->second;
        }

        // D9 strips no aura it did not put on (ArchaedasFight.h): the glow and the ring are ours.
        static void Strip(Creature* boss, ObjectGuid marcher, Color color)
        {
            Creature* c = (boss && boss->IsInWorld()) ? boss->GetMap()->GetCreature(marcher) : nullptr;
            if (!c)
                return;
            c->RemoveAurasDueToSpell(GlowOf(color));
            c->RemoveAurasDueToSpell(RingOf(color));
        }

        void Reshuffle(ArchaedasFight& fight, char const* why)
        {
            if (!_infusion)
                return;
            _infusion->Reshuffle(fight.FightPlayers());     // line 7 and the "infusion-reshuffle" line
            LogMakers("reshuffle", why);
        }

        // HM3: a hammer of `color` (the next in turn when unset) on `target` (a random fight player when unset).
        bool DropHammer(ArchaedasFight& fight, std::optional<Color> color, Player* target, char const* why)
        {
            if (!_hammer)
                return false;
            if (!target)
            {
                std::vector<Player*> const players = fight.FightPlayers();
                if (players.empty())
                    return false;
                target = players[urand(0, uint32(players.size() - 1))];
            }
            Color const c = color ? *color : HammerColorFor(_hammers, _hammerFirst);
            if (!_hammer->Cast(c, target))
                return false;
            ++_hammers;
            LogMakers("hammer-dropped", Acore::StringFormat("n={} color={} why={}", _hammers, ColorName(c), why));
            return true;
        }

        // HM4: the finale at 25%: yell 10, the hammers stop, the first wall at once and one every 8 s.
        void StartFinale(ArchaedasFight& fight, char const* why)
        {
            if (_wall)
                return;
            _wall = true;
            _wallAxis = frand(0.f, DungeonKit::kTwoPi);
            fight.Say(YELL_WALL);
            if (Tune::kHoldWakesInWall)
                fight.HoldWakes(true);
            LogMakers("wall-of-stone", Acore::StringFormat("why={} axis={:.2f} health={:.1f}%", why, _wallAxis,
                fight.Boss() ? fight.Boss()->GetHealthPct() : 0.f));
            RaiseWall(fight, why);
            _wallDueMs = fight.ClockMs() + Tune::kWallEveryMs;
        }

        void RaiseWall(ArchaedasFight& fight, char const* why)
        {
            Creature* boss = fight.Boss();
            if (!boss)
                return;
            WallStart const at = WallStartFor(_walls, _wallAxis);
            float const facing = at.facing;
            std::weak_ptr<std::vector<QueuedKnock>> const knocks = _knocks;

            DungeonKit::WallSequence ws;
            ws.facing = facing;
            ws.travelYd = Tune::kWallTravelYd;
            ws.widthYd = Tune::kWallWidthYd;
            ws.bandYd = Tune::kWallBandYd;
            ws.speed = Tune::kWallSpeed;
            ws.walls = 1;
            ws.firstWarnMs = Tune::kWallWarnMs;
            ws.decorate = [knocks, facing](MechanicRef& ref, uint32)
            {
                ref.Damage(Tune::kWallHitPct).TankDamage(Tune::kWallHitPct).School(SPELL_SCHOOL_NORMAL)
                    .Spell(SPELL_WALL_HIT).ZTolerance(kSameFloorYd).Tag(TAG_HM_WALL)
                    .OnHit([knocks, facing](Unit* hit)
                    {
                        if (!hit || !hit->IsPlayer())
                            return;
                        if (std::shared_ptr<std::vector<QueuedKnock>> const q = knocks.lock())
                            q->push_back({ hit->GetGUID(), facing });
                    });
            };
            ws.within = _bounds;
            DungeonKit::ColorWallSpec colors;
            colors.segmentYd = Tune::kWallSegmentYd;
            for (uint8 i = 0; i < 2; ++i)
            {
                colors.carriers[i].entry = NPC_WALL_STALKER;
                colors.carriers[i].aura = RingOf(WallColorOf(i));
                colors.carriers[i].spacingYd = Tune::kWallCarrierSpacingYd;
                colors.carriers[i].maxCount = Tune::kWallCarrierMax;
            }
            // Front c is for the players of color c (its gaps are their segments): the other color's segments hit them.
            // It hits everyone not wearing the other color, so a colorless player is on both fronts (R-2-S3 m-2).
            colors.decorate = [](MechanicRef& ref, uint32, uint8 c)
            {
                BossMechanics::Eligibility notOther;
                notOther.auraSpell = WallFrontSkipAura(c);
                notOther.maxStacks = 0;
                notOther.playersOnly = true;
                ref.Eligible(notOther);
            };
            ws.colors = colors;
            ws.dungeon = kLogDungeon;
            ws.boss = kKey;
            uint32 const id = _fronts.StartWalls(boss, Position(at.start.x, at.start.y, kArchaedasFloorZ),
                std::move(ws));
            ++_walls;
            LogMakers("wall", Acore::StringFormat("n={} id={} facing={:.2f} from=({:.1f}, {:.1f}) why={}{}", _walls, id,
                facing, at.start.x, at.start.y, why, id ? "" : " refused=1"));
        }

        void FlushKnocks(Creature* boss)
        {
            if (_knocks->empty())
                return;
            std::vector<QueuedKnock> knocks;
            knocks.swap(*_knocks);
            for (QueuedKnock const& k : knocks)
            {
                Player* p = ObjectAccessor::GetPlayer(*boss, k.player);
                if (!Counts(p) || !UldamanRework::SameFloor(boss, p))
                    continue;
                Vec2 const at = DungeonKit::PlaneOf(p);
                UldamanArchaedas::Knock const throwTo = KnockAlongWall(k.facing, at);
                Vec2 const src = DungeonKit::Advance(at, throwTo.bearing, -1.f);
                p->KnockbackFrom(src.x, src.y, DungeonKit::PushSpeedXY(throwTo.distance,
                    UldamanArchaedas::Tune::kKnockSpeedZ), UldamanArchaedas::Tune::kKnockSpeedZ);
                ++_knocked;
            }
        }

        void Unregister()
        {
            std::lock_guard<std::mutex> guard(RunningLock());
            auto it = Running().find(_boss.GetRawValue());
            if (it != Running().end() && it->second == this)
                Running().erase(it);
        }

        ArchaedasFight& _fight;
        BossMechanics::SpotBounds const _bounds;
        ObjectGuid _boss;
        std::unique_ptr<MakersLights::InfusionFrame> _infusion;
        std::unique_ptr<MakersLights::MakersHammer> _hammer;
        DungeonKit::FrontDirector _fronts;
        std::shared_ptr<std::vector<QueuedKnock>> _knocks = std::make_shared<std::vector<QueuedKnock>>();
        std::unordered_map<ObjectGuid, Color> _colors;     // the lit and walking marchers this package colored
        uint64 _reshuffleDueMs = 0;
        uint64 _hammerDueMs = 0;
        uint64 _wallDueMs = 0;
        uint64 _wakeAtMs = 0;
        float _wallAxis = 0.f;
        Color _hammerFirst = Color::Holy;
        Color _wakeFirst = Color::Holy;
        uint32 _wakeIndex = 0;
        uint32 _colored = 0;
        uint32 _stopped = 0;
        uint32 _hammers = 0;
        uint32 _walls = 0;
        uint32 _knocked = 0;
        bool _wakeSeen = false;
        bool _wall = false;
        bool _engaged = false;
    };

    // ----------------------------------------------------------------------------------------------------------------
    // `.dbtest uldaman makers <subcommand>`
    // ----------------------------------------------------------------------------------------------------------------

    MakersLightsPackage* RunningPackage(ChatHandler* handler, Creature** bossOut = nullptr)
    {
        Creature* boss = UldamanTest::FindBoss(handler, NPC_ARCHAEDAS);
        if (!boss)
            return nullptr;
        if (bossOut)
            *bossOut = boss;
        std::lock_guard<std::mutex> guard(RunningLock());
        auto it = Running().find(boss->GetGUID().GetRawValue());
        return it == Running().end() ? nullptr : it->second;
    }

    bool HandleState(ChatHandler* handler)
    {
        if (!UldamanTest::RequireUldaman(handler))
            return false;
        Creature* boss = nullptr;
        MakersLightsPackage* package = RunningPackage(handler, &boss);
        if (!boss)
            return false;
        InstanceScript* instance = boss->GetInstanceScript();
        handler->PSendSysMessage("makers: registered={} flag={} verdict={} armed={} heroic={}",
            UldamanArchaedas::ArchaedasHardModeRegistered() ? 1 : 0, instance ? instance->GetData(DATA_HARD_MODE) : 0,
            instance ? instance->GetData(DATA_HARD_MODE_VERDICT) : 0, IsHardModeArmed(instance) ? 1 : 0,
            DungeonKit::IsHeroicMap(boss) ? 1 : 0);
        handler->PSendSysMessage("makers: {}", package ? package->Describe()
            : std::string("no package running (an armed heroic pull builds one)"));
        return true;
    }

    bool Report(ChatHandler* handler, std::string const& error, char const* what)
    {
        if (!error.empty())
        {
            handler->SendErrorMessage("{}", error);
            return false;
        }
        handler->PSendSysMessage("makers: {}.", what);
        return true;
    }

    bool HandleReshuffle(ChatHandler* handler)
    {
        MakersLightsPackage* package = RunningPackage(handler);
        if (!package)
        {
            handler->SendErrorMessage("The Makers' Lights is not running (an armed heroic pull).");
            return false;
        }
        return Report(handler, package->TestReshuffle(), "the colors reshuffled (HM1)");
    }

    // `.dbtest uldaman makers hammer [holy|arcane]` on the selected player (or a random one).
    bool HandleHammer(ChatHandler* handler, Optional<std::string> color)
    {
        MakersLightsPackage* package = RunningPackage(handler);
        if (!package)
        {
            handler->SendErrorMessage("The Makers' Lights is not running (an armed heroic pull).");
            return false;
        }
        std::optional<Color> c;
        if (color && *color == "holy")
            c = Color::Holy;
        else if (color && *color == "arcane")
            c = Color::Arcane;
        Player* target = handler->getSelectedPlayer();
        return Report(handler, package->TestHammer(c, target), "a hammer (HM3)");
    }

    bool HandleWall(ChatHandler* handler)
    {
        MakersLightsPackage* package = RunningPackage(handler);
        if (!package)
        {
            handler->SendErrorMessage("The Makers' Lights is not running (an armed heroic pull).");
            return false;
        }
        return Report(handler, package->TestWall(), "the Wall of Stone (HM4: the finale, or one more wall)");
    }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "state",     HandleState,     SEC_GAMEMASTER, Console::No },
            { "reshuffle", HandleReshuffle, SEC_GAMEMASTER, Console::No },
            { "hammer",    HandleHammer,    SEC_GAMEMASTER, Console::No },
            { "wall",      HandleWall,      SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_archaedas_hard_mode()
{
    // The package for every armed pull (D9 asks it only on heroic with the committed flag; checked again here).
    UldamanArchaedas::RegisterArchaedasHardMode([](ArchaedasFight& fight) -> std::unique_ptr<ArchaedasHardMode>
    {
        Creature* boss = fight.Boss();
        InstanceScript* instance = fight.Instance();
        if (!boss || !DungeonKit::IsHeroicMap(boss) || !instance || !instance->GetData(DATA_HARD_MODE))
            return nullptr;
        return std::make_unique<MakersLightsPackage>(fight);
    });
    UldamanTest::RegisterBoss("makers", TestCommands());
}
