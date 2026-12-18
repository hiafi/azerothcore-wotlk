/*
 * mod-dungeon-bosses, Maraudon D8: Tinkerer Gizlock (13601), slot SLOT_GIZLOCK (5), the goblin claim jumper on the
 * Pristine Waters ledge (spawn 56538 moved by the S0 rev to kGizlockSpot, ruling 6, section 7 #18 A; a 0.83 yd wade).
 * Normal at 48 (230,000), heroic (480,000, H's heroic copy). Build spec docs/dungeons/maraudon-rework.md "Tinkerer
 * Gizlock" (S:1423-1599, Build spec 1565-1599); handoff section 3.5 D8 digest, 3.6, 3.8, 3.11 (P1 BarLatch, P2 floor
 * filter, P5 the heroic ZoneSet field, P6 the moving mine), section 10 (#8 A, #18 A). Bound by apps/dbc-tools
 * source/npcs/maraudon/tinkerer_gizlock.py (S0's binding, his spells 222760-222775, the mine 302084 and the Bomb's
 * blast stalker 302085); numbers and rules in GizlockLogic.h; health MaraudonRework.h Health::kGizlock.
 *
 *   Shoot       the stock 16100 on his target every 2 s while it stands out of his melee range (a bullet look rides
 *               it, SV 567); never during a bar or the gun.
 *   Bomb        6 s, then every 12 s: a 2 s bar at two random players, the tank included, each under a 5 yd circle
 *               (the registry's, tag 1340): 30% (heroic 60%) and Weakened. Each landing scatters 2 (heroic 3)
 *               Hypertech Mines within 8 yd of it, never within 4 yd of a player, on the floor (rule 133).
 *   Mines       arm 3 s (the mine blinks), then bury. A player within 3 yd of an armed mine sets it off: 35% (heroic
 *               70%) and Weakened to everyone within 5 yd; mines last until set off. Normal: the kit's TwoRingMines,
 *               cap 16 (a Bomb at the cap scatters none), no chains, a mound shows, the rings are seen only under a
 *               flash (SeenOnlyWith). Heroic: ONE kit MineField (one ZoneSet, polled triggers; section 7 #8 A), no cap
 *               (a server ceiling of 150, logged), Chain Reaction within 8 yd, nothing shows between flashes. A blast
 *               within 5 yd of him takes 1% of his health (tag 1346; never the killing blow). A player's trip yells.
 *   Flash Bomb  10 s, then every 20 s: a 1.5 s bar, then 8% (heroic 15%) Fire to every fight player; every mine
 *               glows 6 s and the players see the mines' markers 6 s (the detection aura).
 *   Dragon Gun  18 s, then every 25 s: the emote, a 2 s wind-up at his target (rooted, facing it), then an 8 s channel:
 *               the registry's 20 yd, 30 degree cone on his facing (tag 1343), 8% (heroic 15%) a second, no Weakened,
 *               the tank not exempt; he turns after his target at most 30 degrees a second. Every mine the flame
 *               touches goes off (tag 1344 in the log). Bomb and Flash Bomb wait for the whole gun.
 *   Beacon      heroic, Mine, Not Yours: 8 s before each wind-up he points at a random player, the tank included
 *               (the emote, the beacon 8 s): every armed mine within 20 yd digs at them at 3.5 yd/s (the field's dig,
 *               a furrow on each; tag 1345); the beacon ends as the gun winds up.
 *
 * Every firing logs one INFO line "maraudon-build gizlock <mechanic> ..." (LogFiring); `.dbtest mara gizlock
 * <subcommand>` fires one (bomb, flash, gun, beacon) and `state` prints the fight.
 *
 * Mirrored stock code (AGENTS.md credit rule): none. The stock SmartAI (Shoot 16100, Bomb 9143, Flash Bomb 29419,
 * Goblin Dragon Gun 21833 and the aggro yell) is replaced, not copied; only its timers and the yell are kept.
 */

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitBarLatch.h"
#include "DungeonKitMineField.h"
#include "DungeonKitMines.h"
#include "GizlockLogic.h"
#include "Map.h"
#include "MaraudonRework.h"
#include "MaraudonShared.h"
#include "MaraudonTestCommand.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "ScriptedCreature.h"
#include "SpellInfo.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include <algorithm>
#include <cmath>
#include <optional>
#include <string>
#include <vector>

using namespace Acore::ChatCommands;
using namespace MaraudonRework;
using namespace Gizlock;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;

namespace
{
    Milliseconds Ms(uint32 ms)
    {
        return Milliseconds(ms);
    }

    bool CountsAsPlayer(Player const* player)
    {
        return player && player->IsInWorld() && player->IsAlive() && !player->IsGameMaster();
    }

    DungeonKit::Vec2 PlaneOfPos(Position const& p)
    {
        return { p.GetPositionX(), p.GetPositionY() };
    }

    // Rule 108 (the switch) and the normal look: a mine's rings show only under a flash (the markers carry
    // invisibility of kSightType; Flash Bomb's aura detects it). The bots read the registry and see them always.
    void MineMarkers(MechanicRef& ref)
    {
        if (Tune::kDrawFloorMarkers)
            ref.SeenOnlyWith(Tune::kSightType);
        else
            ref.NoTelegraph();
        ref.Within(FloorBounds(SLOT_GIZLOCK));
    }

    constexpr DungeonKit::BarSpec kBombBar{ .spell = SPELL_BOMB_BAR, .tag = TAG_BOMB, .name = "bomb" };
    constexpr DungeonKit::BarSpec kFlashBar{ .spell = SPELL_FLASH_BAR, .tag = TAG_NEAR_HIM, .name = "flash-bomb" };
    constexpr DungeonKit::BarSpec kGunBar{ .spell = SPELL_GUN_WINDUP, .tag = TAG_GUN, .name = "dragon-gun" };

    uint32 constexpr kMineBlastDespawnMs = 1000;    // the mine's look outlives its blast this long
    float constexpr kFacingSendRad = 0.01f;         // a turn smaller than this is not sent (packets)
}

// Tinkerer Gizlock 13601 (and the heroic copy)
struct boss_tinkerer_gizlock_rework : public BossAI
{
    explicit boss_tinkerer_gizlock_rework(Creature* creature)
        : BossAI(creature, SLOT_GIZLOCK), _arena(ArenaFor(SLOT_GIZLOCK), LeashOptions(kKey)),
          _room(ArenaFor(SLOT_GIZLOCK)), _bounds(FloorBounds(SLOT_GIZLOCK))
    {
    }

    static boss_tinkerer_gizlock_rework* AIOf(Creature* boss)
    {
        if (!boss || !boss->IsAIEnabled)
            return nullptr;
        return dynamic_cast<boss_tinkerer_gizlock_rework*>(boss->AI());
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Encounter
    // ----------------------------------------------------------------------------------------------------------------
    void Reset() override
    {
        Cleanup("reset");
        _Reset();
        _arena.Reset();
        if (me->IsAlive())
            me->SetFullHealth();    // rule 47 (RB-71)
    }

    void JustEngagedWith(Unit* who) override
    {
        BossAI::JustEngagedWith(who);
        if (!me->IsEngaged())
            return;     // BossAI evaded

        Cleanup("pull");      // a `.dbtest` firing out of combat may have left something behind
        _heroic = DungeonKit::IsHeroicMap(me);
        _engaged = true;
        _beats.Start(_heroic);
        _shootAt = Tune::kShootEveryMs;
        BossMechanics::EncounterOptions options;
        options.bossStateId = SLOT_GIZLOCK;
        Mechanic::BeginEncounter(me, options);
        ConfigureMines();
        Talk(TEXT_AGGRO);
        _arena.Engage(me);
        OnBossPull(me, kKey);
        Log("engage", Acore::StringFormat("heroic={} field={} who={}", _heroic ? 1 : 0,
            _heroic ? "zoneset" : "two-ring-cap-16", who ? who->GetName() : "-"));
    }

    void EnterEvadeMode(EvadeReason why) override
    {
        Log("evade", Acore::StringFormat("reason={} {}", uint32(why), Counts()));
        Cleanup("evade");
        _arena.Reset();
        BossAI::EnterEvadeMode(why);
        if (me->IsAlive())
            me->SetFullHealth();    // rule 47 (RB-71)
    }

    void JustDied(Unit* killer) override
    {
        LogFiring(me, kKey, "death", _now, Acore::StringFormat("killer={} {}", killer ? killer->GetName() : "none",
            Counts()));
        _arena.Reset();
        BossAI::JustDied(killer);
        Cleanup("death");
    }

    // The mines and the blast stalkers are scenery: never zoned into the fight (their SummonSet owns them).
    void JustSummoned(Creature* /*summon*/) override
    {
    }

    void SummonedCreatureDespawn(Creature* summon) override
    {
        if (!summon)
            return;
        BossAI::SummonedCreatureDespawn(summon);
        _scenery.Remove(summon->GetGUID());
    }

    void OnSpellCast(SpellInfo const* spell) override
    {
        BossAI::OnSpellCast(spell);
        if (auto r = _bars.OnSpellCast(me, spell))
            OnBarEnded(*r);
    }

    void OnSpellFailed(SpellInfo const* spell) override
    {
        BossAI::OnSpellFailed(spell);
        if (auto r = _bars.OnSpellFailed(me, spell))
            OnBarEnded(*r);
    }

    void DoAction(int32 action) override
    {
        if (!_engaged)
            return;
        switch (action)
        {
            case ACTION_TEST_BOMB:
                StartBomb();
                break;
            case ACTION_TEST_FLASH:
                StartFlash();
                break;
            case ACTION_TEST_GUN:
                if (_gunPhase == GunPhase::Idle)
                    StartGun();
                break;
            case ACTION_TEST_BEACON:
                if (_heroic)
                    FireBeacon();
                else
                    Log("beacon-refused", "Mine, Not Yours is heroic only");
                break;
            default:
                break;
        }
    }

    uint32 GetData(uint32 id) const override
    {
        switch (id)
        {
            case DATA_TEST_ENGAGED:
                return _engaged ? 1 : 0;
            case DATA_TEST_MINES:
                return LiveMines();
            case DATA_TEST_ARMED:
                return uint32(_heroic ? _field.ArmedCount() : _mines.ArmedCount());
            case DATA_TEST_GUN:
                return uint32(_gunPhase);
            default:
                return 0;
        }
    }

    // `.dbtest mara gizlock state`.
    std::string DescribeState() const
    {
        return Acore::StringFormat("engaged={} heroic={} now={} hp={:.1f} | bomb in {} flash in {} gun in {} beacon in "
            "{} | gun={} facing={:.2f} bar={} | mines={} armed={} landings={} glow={} | {}", _engaged ? 1 : 0,
            _heroic ? 1 : 0, _now, me->GetHealthPct(), Until(_beats.BombAt()), Until(_beats.FlashAt()),
            Until(_beats.GunAt()), Until(_beats.BeaconAt()), uint32(_gunPhase), _gunFacing, _bars.Name(),
            LiveMines(), GetData(DATA_TEST_ARMED), _landings.size(), _now < _glowUntil ? 1 : 0, Counts());
    }

    void UpdateAI(uint32 diff) override
    {
        MaraudonRework::NoAssist(me);       // rule 29, LESSONS L1: every tick, before UpdateVictim
        if (!UpdateVictim())
            return;
        if (!_arena.Update(me, diff))
            return;     // off the arena, or nobody on it for 10 s: evading
        if (!_engaged)
            return;

        _now += diff;
        // Engine order (M16): the bar latch first (a stale bar ends Lost), the Bomb landings (their mines are laid
        // here, never inside the registry's resolve: rule 11), the field (its blasts, the queued chain, the trigger
        // poll, the dig; its onBlast runs inside this call), the mines' looks (bury), the flash's land, the gun
        // (wind-up facing, then the channel's turn and sweep), then the beats, Shoot and melee (none while a bar or
        // the gun runs).
        if (auto r = _bars.Check(me))
            OnBarEnded(*r);
        UpdateLandings();
        if (_heroic)
            _field.Update(me, diff);
        else
            _mines.Update(me, diff);
        UpdateMineLooks();
        if (_flashLandAt && _now >= _flashLandAt)
            FlashLands();
        if (_beaconEndAt && _now >= _beaconEndAt)
            EndBeacon("time");
        if (_gunPhase != GunPhase::Idle)
        {
            UpdateGun(diff);
            if (_gunPhase != GunPhase::Idle)
            {
                UpdateBeats();      // only the beacon can fire while the gun runs
                return;             // no Shoot, no melee while the gun runs
            }
        }
        UpdateBeats();
        if (_bars.Busy(me) || _gunPhase != GunPhase::Idle)
            return;
        UpdateShoot();
        DoMeleeAttackIfReady();
    }

    // ---- called from the kit's callbacks (never a registry callback: TwoRingMines and MineField call onBlast and the
    // dig's hooks from their own Update) ------------------------------------------------------------------------------

    void OnMineBlast(uint32 id, Position const& at, GuidSet const& hit, bool tripped)
    {
        ++_blasts;
        bool const swept = _sweeping;
        if (swept)
            ++_swept;
        else if (tripped)
            ++_tripped;
        else
            ++_chained;
        if (MineRec* rec = FindMine(id))
        {
            if (Creature* look = ObjectAccessor::GetCreature(*me, rec->unit))
            {
                look->RemoveAurasDueToSpell(SPELL_MINE_GLOW);
                look->RemoveAurasDueToSpell(SPELL_FURROW);
                look->CastSpell(look, SPELL_MINE_BLAST_LOOK, true);
                look->DespawnOrUnsummon(Ms(kMineBlastDespawnMs));
            }
            ForgetMine(id);
        }
        bool nearHim = false;
        if (me->IsAlive() && NearHim(PlaneOfPos(at), DungeonKit::PlaneOf(me)))
        {
            nearHim = true;
            uint32 const amount = NearHimAmount(me->GetMaxHealth());
            if (NearHimAllowed(me->GetHealth(), amount))
            {
                int32 const bp = int32(amount);
                me->CastCustomSpell(me, SPELL_MINE_SELF_HIT, &bp, nullptr, nullptr, true);
                ++_nearHim;
            }
            else
                Log("near-him-spared", Acore::StringFormat("health={} amount={} (never the killing blow)",
                    me->GetHealth(), amount));
        }
        if (tripped && YellDue(_now, _lastYellAt, _yelled))
        {
            Talk(TEXT_MINE_TRIPPED);
            _lastYellAt = _now;
            _yelled = true;
        }
        Log("mine-blast", Acore::StringFormat("id={} why={} tag={} hit={} near_him={} at=({:.1f}, {:.1f}) live={}", id,
            swept ? "flame" : (tripped ? "tripped" : "chain"), uint32(swept ? TAG_SWEPT
                : (_heroic ? TAG_FIELD : TAG_MINE)), hit.size(), nearHim ? 1 : 0, at.GetPositionX(),
            at.GetPositionY(), LiveMines()));
    }

    void OnMineMove(uint32 id, Position const& to)
    {
        MineRec* rec = FindMine(id);
        if (!rec)
            return;
        Creature* look = ObjectAccessor::GetCreature(*me, rec->unit);
        if (!look)
            return;
        if (!rec->digging)
        {
            rec->digging = true;
            look->CastSpell(look, SPELL_FURROW, true);
            DungeonKit::SetRunSpeedPct(look, Tune::kDigSpeed / 7.f * 100.f);
        }
        look->GetMotionMaster()->MovePoint(0, to);
    }

    void OnDigEnd()
    {
        uint32 diggers = 0;
        for (MineRec& rec : _mineRecs)
        {
            if (!rec.digging)
                continue;
            rec.digging = false;
            ++diggers;
            if (Creature* look = ObjectAccessor::GetCreature(*me, rec.unit))
            {
                look->RemoveAurasDueToSpell(SPELL_FURROW);
                look->GetMotionMaster()->Clear();
                look->StopMoving();
            }
        }
        Log("dig-end", Acore::StringFormat("tag={} diggers={} live={}", uint32(TAG_DIG), diggers, LiveMines()));
    }

private:
    struct Landing
    {
        Position at;
        MechanicHandle handle;
        uint32 landAt = 0;
    };

    struct MineRec
    {
        uint32 id = 0;
        ObjectGuid unit;
        uint32 buryAt = 0;
        bool buried = false;
        bool digging = false;
    };

    // ---- logs ------------------------------------------------------------------------------------------------------

    void Log(char const* mechanic, std::string const& detail = {}) const
    {
        LogFiring(me, kKey, mechanic, _now, Acore::StringFormat("hp={:.0f} {}", me->GetHealthPct(), detail));
    }

    std::string Until(uint64 at) const
    {
        if (at == kNever)
            return "-";
        return at > _now ? std::to_string(at - _now) : std::string("0");
    }

    std::string Counts() const
    {
        return Acore::StringFormat("bombs={} flashes={} guns={} beacons={} laid={} blasts={} tripped={} swept={} "
            "chained={} near_him={} live={}", _bombs, _flashes, _guns, _beacons, _laid, _blasts, _tripped, _swept,
            _chained, _nearHim, LiveMines());
    }

    uint32 LiveMines() const
    {
        return uint32(_heroic ? _field.Count() : _mines.Count());
    }

    // ---- picks -----------------------------------------------------------------------------------------------------

    std::vector<Player*> FightPlayers() const
    {
        std::vector<Player*> out;
        for (auto const& ref : me->GetMap()->GetPlayers())
        {
            Player* player = ref.GetSource();
            if (CountsAsPlayer(player) && me->IsInCombatWith(player))
                out.push_back(player);
        }
        return out;
    }

    // `count` distinct random players, the tank included (rule 93), only those on his ledge (B14: the stranded never).
    std::vector<Player*> PickOnLedge(uint32 count) const
    {
        DungeonKit::PickRule rule = RandomPlayerRule();
        GuidSet off;
        for (Player* player : FightPlayers())
            if (!_room.Contains(DungeonKit::PlaneOf(player), player->GetPositionZ()))
                off.insert(player->GetGUID());
        DungeonKit::ExcludeGuids(rule, off);
        return DungeonKit::PickPlayers(me, rule, count);
    }

    std::vector<DungeonKit::Vec2> PlayerSpots() const
    {
        std::vector<DungeonKit::Vec2> out;
        for (auto const& ref : me->GetMap()->GetPlayers())
            if (Player* player = ref.GetSource(); CountsAsPlayer(player))
                out.push_back(DungeonKit::PlaneOf(player));
        return out;
    }

    // A scatter spot within 8 yd of the landing, never within 4 yd of a player, on his floor (rule 133: a pick off
    // the floor slides inward toward the landing; one that still fails re-rolls).
    std::optional<Position> ScatterSpot(Position const& landing, std::vector<DungeonKit::Vec2> const& players) const
    {
        FloorFilter filter = FloorFilterFor(SLOT_GIZLOCK, landing.GetPositionZ());
        filter.minFromCenterYd = 0.f;       // the slide runs toward the Bomb's landing, not toward him
        DungeonKit::Vec2 const center = PlaneOfPos(landing);
        for (uint32 i = 0; i < Tune::kScatterTries; ++i)
        {
            DungeonKit::Vec2 const wanted = ScatterPoint(center, frand(0.f, 1.f), frand(0.f, 1.f));
            std::optional<Position> spot = SlideToFloor(me, filter, center, wanted);
            if (spot && ScatterOk(PlaneOfPos(*spot), center, players))
                return spot;
        }
        return std::nullopt;
    }

    // ---- the mines -------------------------------------------------------------------------------------------------

    void ConfigureMines()
    {
        auto onBlast = [](Creature* owner, uint32 id, Position const& at, GuidSet const& hit, bool tripped)
        {
            if (boss_tinkerer_gizlock_rework* ai = AIOf(owner))
                ai->OnMineBlast(id, at, hit, tripped);
        };
        if (!_heroic)
        {
            DungeonKit::TwoRingMineSpec spec;
            spec.triggerYd = Tune::kMineTriggerYd;
            spec.blastYd = Tune::kMineBlastYd;
            spec.zBand = Tune::kMineZBandYd;
            spec.arm = Ms(Tune::kMineArmMs);
            spec.grace = Ms(Tune::kMineGraceMs.normal);
            spec.life = Ms(0);                      // until something sets it off
            spec.pct = Tune::kMinePct.normal;
            spec.tankPct = Tune::kMinePct.normal;
            spec.school = SPELL_SCHOOL_FIRE;
            spec.spellId = SPELL_MINE_HIT;
            spec.weakened = true;
            spec.drawBlast = true;
            spec.tag = TAG_MINE;
            spec.configureTrigger = MineMarkers;
            spec.configureBlast = MineMarkers;
            spec.onBlast = onBlast;
            spec.dungeon = kLogDungeon;
            spec.boss = kKey;
            spec.name = "mine";
            _mines.Configure(std::move(spec));
            return;
        }
        DungeonKit::MineFieldSpec spec;
        spec.triggerYd = Tune::kMineTriggerYd;
        spec.blastYd = Tune::kMineBlastYd;
        spec.zBand = Tune::kMineZBandYd;
        spec.arm = Ms(Tune::kMineArmMs);
        spec.grace = Ms(Tune::kMineGraceMs.heroic);
        spec.life = Ms(0);
        spec.chainYd = Tune::kChainYd.heroic;
        spec.chainArmedOnly = false;                // "a blast sets off every mine within 8 yd" (KT-MAR Q3)
        spec.pct = Tune::kMinePct.heroic;
        spec.tankPct = Tune::kMinePct.heroic;
        spec.school = SPELL_SCHOOL_FIRE;
        spec.spellId = SPELL_MINE_HIT;
        spec.weakened = true;
        spec.tag = TAG_FIELD;
        spec.rings = false;                         // nothing shows (ruling 8); the mines' glow is the look
        spec.configureSet = [](MechanicRef& ref) { ref.Within(FloorBounds(SLOT_GIZLOCK)); };
        spec.onBlast = onBlast;
        spec.dungeon = kLogDungeon;
        spec.boss = kKey;
        spec.name = "mine";
        _field.Configure(std::move(spec));
    }

    // One Bomb's mines round its landing (normal: up to the cap; heroic: three, the ceiling after).
    void ScatterMines(Position const& landing)
    {
        uint32 const want = MinesToLay(_heroic, LiveMines());
        if (!want)
        {
            Log("mine-cap", Acore::StringFormat("live={} cap={}: this Bomb scatters none", LiveMines(),
                Tune::kMineCapNormal));
            return;
        }
        std::vector<DungeonKit::Vec2> const players = PlayerSpots();
        uint32 laid = 0;
        for (uint32 i = 0; i < want; ++i)
        {
            std::optional<Position> const spot = ScatterSpot(landing, players);
            if (!spot)
            {
                Log("mine-none", "no floor cell 4 yd clear of the players within 8 yd (rule 133)");
                continue;
            }
            uint32 const id = _heroic ? _field.Add(me, *spot) : _mines.Add(me, *spot);
            if (!id)
            {
                Log("mine-refused");
                continue;
            }
            AddMineLook(id, *spot);
            ++laid;
            ++_laid;
            if (_laid % Tune::kMineLogEvery == 0)
                Log("mines-live", Acore::StringFormat("laid={} live={} (heroic: no cap, one ZoneSet)", _laid,
                    LiveMines()));
        }
        if (_heroic)
            while (OverCeiling(LiveMines()) && !_mineRecs.empty())
            {
                uint32 const oldest = _mineRecs.front().id;
                _field.Remove(me, oldest);
                if (Creature* look = ObjectAccessor::GetCreature(*me, _mineRecs.front().unit))
                    look->DespawnOrUnsummon();
                ForgetMine(oldest);
                Log("mine-ceiling", Acore::StringFormat("live={} ceiling={}: the oldest fizzles", LiveMines(),
                    Tune::kMineCeiling));
            }
        Log("scatter", Acore::StringFormat("laid={} want={} at=({:.1f}, {:.1f}) live={}", laid, want,
            landing.GetPositionX(), landing.GetPositionY(), LiveMines()));
    }

    // The mine's look: Goblin Land Mine's model, large, blinking while it arms.
    void AddMineLook(uint32 id, Position const& at)
    {
        MineRec rec;
        rec.id = id;
        rec.buryAt = _now + Tune::kMineArmMs;
        Position spot = at;
        spot.SetOrientation(frand(0.f, DungeonKit::kTwoPi));
        if (TempSummon* look = me->SummonCreature(NPC_HYPERTECH_MINE, spot, TEMPSUMMON_MANUAL_DESPAWN))
        {
            look->SetReactState(REACT_PASSIVE);
            look->SetDisplayId(Visual::kMineDisplay, Tune::kMineArmScale);
            look->CastSpell(look, SPELL_MINE_GLOW, true);
            _scenery.Add(look);
            rec.unit = look->GetGUID();
        }
        _mineRecs.push_back(rec);
    }

    // Armed: it buries itself (normal a mound, heroic nothing); the glow stays only under a flash.
    void UpdateMineLooks()
    {
        bool const glowing = _now < _glowUntil;
        for (MineRec& rec : _mineRecs)
        {
            if (rec.buried || _now < rec.buryAt)
                continue;
            rec.buried = true;
            if (Creature* look = ObjectAccessor::GetCreature(*me, rec.unit))
            {
                look->SetDisplayId(_heroic ? Visual::kInvisibleDisplay : Visual::kMoundDisplay);
                if (!glowing)
                    look->RemoveAurasDueToSpell(SPELL_MINE_GLOW);
            }
        }
    }

    MineRec* FindMine(uint32 id)
    {
        auto it = std::find_if(_mineRecs.begin(), _mineRecs.end(), [id](MineRec const& r) { return r.id == id; });
        return it == _mineRecs.end() ? nullptr : &*it;
    }

    void ForgetMine(uint32 id)
    {
        auto it = std::find_if(_mineRecs.begin(), _mineRecs.end(), [id](MineRec const& r) { return r.id == id; });
        if (it == _mineRecs.end())
            return;
        _scenery.Remove(it->unit);
        _mineRecs.erase(it);
    }

    // ---- the beats -------------------------------------------------------------------------------------------------

    void UpdateBeats()
    {
        Beat const beat = _beats.Due(_now, _bars.Busy(me), _gunPhase != GunPhase::Idle);
        switch (beat)
        {
            case Beat::Beacon:
                _beats.Fired(beat, _now);
                FireBeacon();
                break;
            case Beat::Gun:
                if (StartGun())
                    _beats.Fired(beat, _now);
                else
                    _beats.Retry(beat, _now + DungeonKit::BarLatch::RetryMs(kGunBar));
                break;
            case Beat::Bomb:
                if (StartBomb())
                    _beats.Fired(beat, _now);
                else
                    _beats.Retry(beat, _now + DungeonKit::BarLatch::RetryMs(kBombBar));
                break;
            case Beat::Flash:
                if (StartFlash())
                    _beats.Fired(beat, _now);
                else
                    _beats.Retry(beat, _now + DungeonKit::BarLatch::RetryMs(kFlashBar));
                break;
            default:
                break;
        }
    }

    void OnBarEnded(DungeonKit::BarResult const& r)
    {
        if (r.Landed() || r.end == DungeonKit::BarEnd::Died)
            return;
        // No bar carries a hit: the Bomb circles, the flash and the gun land on their own clocks (rule 86).
        Log("bar-lost", Acore::StringFormat("tag={} end={}", r.tag, uint32(r.end)));
    }

    // ---- Shoot -----------------------------------------------------------------------------------------------------

    void UpdateShoot()
    {
        if (_now < _shootAt)
            return;
        _shootAt = _now + Tune::kShootEveryMs;
        Unit* victim = me->GetVictim();
        if (!victim || me->IsWithinMeleeRange(victim))
            return;         // in melee his swing is the pressure
        me->CastSpell(victim, kSpellShoot, true);
        me->CastSpell(victim, SPELL_SHOOT_LOOK, true);
    }

    // ---- Bomb ------------------------------------------------------------------------------------------------------

    // The bar, and a 5 yd circle under each of two random players (the tank included). False: the bar did not start
    // (retry); true with no target: spent.
    bool StartBomb()
    {
        std::vector<Player*> const targets = PickOnLedge(Tune::kBombTargets);
        if (targets.empty())
        {
            Log("bomb-none", "nobody on the ledge");
            return true;
        }
        if (_bars.Start(me, nullptr, kBombBar) != DungeonKit::BarStart::Started)
            return false;
        ++_bombs;
        float const pct = Tune::kBombPct(_heroic);
        std::string names;
        for (Player* target : targets)
        {
            Landing l;
            l.at = target->GetPosition();
            l.landAt = _now + Tune::kBombCastMs;
            MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(l.at), Tune::kBombRadiusYd,
                Ms(Tune::kBombCastMs));
            if (ref.IsValid())
            {
                ref.Damage(pct).TankDamage(pct).School(SPELL_SCHOOL_FIRE).Spell(SPELL_BOMB_HIT).Weakened()
                    .Within(_bounds).Tag(TAG_BOMB);
                l.handle = ref.Handle();
            }
            else
                Log("bomb-refused", "the registry refused the circle; the Bomb still lands and scatters");
            _landings.push_back(l);
            names += Acore::StringFormat("{}{}", names.empty() ? "" : ",", target->GetName());
        }
        Log("bomb", Acore::StringFormat("count={} tag={} at={} pct={:.0f} mines_each={}", _bombs, uint32(TAG_BOMB),
            names, pct, MinesToLay(_heroic, 0)));
        return true;
    }

    // At each landing's end the blast's look and its mines (the registry resolved the hit itself).
    void UpdateLandings()
    {
        for (auto it = _landings.begin(); it != _landings.end();)
        {
            if (_now < it->landAt)
            {
                ++it;
                continue;
            }
            Position const at = it->at;
            it = _landings.erase(it);
            if (TempSummon* blast = me->SummonCreature(NPC_BOMB_BLAST, at, TEMPSUMMON_TIMED_DESPAWN,
                Tune::kBlastStalkerMs))
            {
                blast->SetReactState(REACT_PASSIVE);
                blast->CastSpell(blast, SPELL_BOMB_LOOK, true);
                _scenery.Add(blast);
            }
            ScatterMines(at);
        }
    }

    // ---- Flash Bomb ------------------------------------------------------------------------------------------------

    bool StartFlash()
    {
        if (_bars.Start(me, nullptr, kFlashBar) != DungeonKit::BarStart::Started)
            return false;
        _flashLandAt = _now + Tune::kFlashCastMs;
        Log("flash-bomb", Acore::StringFormat("lands_in={}", Tune::kFlashCastMs));
        return true;
    }

    // 8% (heroic 15%) to every fight player, the sight 6 s; every mine glows 6 s.
    void FlashLands()
    {
        _flashLandAt = 0;
        ++_flashes;
        float const pct = Tune::kFlashPct(_heroic);
        uint32 hit = 0;
        for (Player* player : FightPlayers())
        {
            int32 const amount = int32(DungeonKit::RefFlatOn(me, player, pct));
            if (amount > 0)
                me->CastCustomSpell(player, SPELL_FLASH_HIT, &amount, nullptr, nullptr, true);
            me->CastSpell(player, SPELL_FLASH_SIGHT, true);
            ++hit;
        }
        _glowUntil = _now + Tune::kFlashGlowMs;
        uint32 glowing = 0;
        for (MineRec const& rec : _mineRecs)
            if (Creature* look = ObjectAccessor::GetCreature(*me, rec.unit))
            {
                look->CastSpell(look, SPELL_MINE_GLOW, true);
                ++glowing;
            }
        Log("flash", Acore::StringFormat("count={} tag={} hit={} pct={:.0f} glowing={} glow_ms={}", _flashes,
            uint32(TAG_NEAR_HIM), hit, pct, glowing, Tune::kFlashGlowMs));
    }

    // ---- Goblin Dragon Gun -----------------------------------------------------------------------------------------

    Unit* GunTarget()
    {
        Unit* target = ObjectAccessor::GetUnit(*me, _gunTarget);
        if (!target || !target->IsAlive() || !me->IsInCombatWith(target))
        {
            target = SelectTarget(SelectTargetMethod::MaxThreat, 0);
            _gunTarget = target ? target->GetGUID() : ObjectGuid::Empty;
        }
        return target;
    }

    void Face(float facing)
    {
        _gunFacing = facing;
        if (std::fabs(AngleDelta(_sentFacing, facing)) < kFacingSendRad)
            return;
        _sentFacing = facing;
        me->SetFacingTo(facing);
    }

    // The emote, the wind-up bar at his target (he roots and faces it), the cone's warning. False: the bar did not
    // start (retry).
    bool StartGun()
    {
        Unit* victim = me->GetVictim();
        if (!victim)
            return false;
        if (_bars.Start(me, nullptr, kGunBar) != DungeonKit::BarStart::Started)
            return false;
        EndBeacon("windup");                // "the beacon ends as the gun winds up"
        ++_guns;
        _gunTarget = victim->GetGUID();
        _gunPhase = GunPhase::Windup;
        _gunPhaseEnd = _now + Tune::kGunWindupMs;
        me->SetReactState(REACT_PASSIVE);   // UpdateVictim stops the chase; the turn is the script's
        me->GetMotionMaster()->Clear();
        me->StopMoving();
        me->SetControlled(true, UNIT_STATE_ROOT);
        me->SetTarget();
        _sentFacing = me->GetOrientation() + DungeonKit::kPi;  // the first Face always sends
        Face(me->GetAbsoluteAngle(victim->GetPositionX(), victim->GetPositionY()));
        Talk(TEXT_GUN);
        float const pct = Tune::kGunPct(_heroic);
        MechanicRef ref = Mechanic::Cone(me, me, Tune::kGunAngleDeg, Tune::kGunLengthYd, Ms(Tune::kGunWindupMs));
        if (ref.IsValid())
        {
            // Not TankExempt: the tank circles ahead of it. ExactFacing: the script drives the turn at a known rate
            // (BFD CLEAR2's lesson: a fanned facing left the bots no way out).
            ref.FollowFacing().Persistent(Ms(Tune::kGunChannelMs), Ms(Tune::kGunTickMs)).Damage(pct).TankDamage(pct)
                .School(SPELL_SCHOOL_FIRE).Spell(SPELL_GUN_FLAME).ExactFacing().Within(_bounds).Tag(TAG_GUN);
            _gunCone = ref.Handle();
        }
        else
            Log("gun-refused", "the registry refused the cone; the flame still sweeps the mines");
        Log("gun", Acore::StringFormat("count={} tag={} target={} pct={:.0f} windup={} channel={}", _guns,
            uint32(TAG_GUN), victim->GetName(), pct, Tune::kGunWindupMs, Tune::kGunChannelMs));
        return true;
    }

    void UpdateGun(uint32 diff)
    {
        Unit* target = GunTarget();
        if (_gunPhase == GunPhase::Windup)
        {
            if (target)
                Face(me->GetAbsoluteAngle(target->GetPositionX(), target->GetPositionY()));    // aimed at his target
            if (_now < _gunPhaseEnd)
                return;
            _gunPhase = GunPhase::Channel;
            _gunPhaseEnd = _now + Tune::kGunChannelMs;
            me->SetGuidValue(UNIT_FIELD_CHANNEL_OBJECT, ObjectGuid::Empty);
            me->SetUInt32Value(UNIT_CHANNEL_SPELL, SPELL_GUN_CHANNEL);
            _channelSwept = 0;
            Log("gun-flame", Acore::StringFormat("facing={:.2f}", _gunFacing));
            Sweep();
            return;
        }
        if (target)
            Face(TurnToward(_gunFacing, me->GetAbsoluteAngle(target->GetPositionX(), target->GetPositionY()), diff));
        Sweep();
        if (_now >= _gunPhaseEnd)
            EndGun("channel-end", true);
    }

    // Every mine inside the flame goes off now (armed or arming); each blast still hits within 5 yd.
    void Sweep()
    {
        DungeonKit::Vec2 const origin = DungeonKit::PlaneOf(me);
        float const facing = _gunFacing;
        float const z = me->GetPositionZ();
        uint32 swept = 0;
        _sweeping = true;
        if (_heroic)
            swept = _field.DetonateWhere(me, [origin, facing, z](uint32 /*id*/, Position const& at)
            {
                return std::fabs(at.GetPositionZ() - z) <= Tune::kMineZBandYd
                    && InFlame(origin, facing, PlaneOfPos(at));
            });
        else
            for (uint32 const id : _mines.Ids())
            {
                std::optional<Position> const at = _mines.PositionOf(id);
                if (at && std::fabs(at->GetPositionZ() - z) <= Tune::kMineZBandYd
                    && InFlame(origin, facing, PlaneOfPos(*at)) && _mines.Detonate(me, id))
                    ++swept;
            }
        _sweeping = false;
        _channelSwept += swept;
    }

    // The channel's end (`ran`: the cone ends on its own clock) or a reset (the cone is taken down): the channel
    // look goes, he unroots and fights on.
    void EndGun(char const* why, bool ran = false)
    {
        if (_gunPhase == GunPhase::Idle)
            return;
        bool const channeled = _gunPhase == GunPhase::Channel;
        _gunPhase = GunPhase::Idle;
        _gunPhaseEnd = 0;
        _gunTarget.Clear();
        if (_gunCone && !ran)
            Mechanic::Cancel(me, _gunCone);
        _gunCone = {};
        me->SetGuidValue(UNIT_FIELD_CHANNEL_OBJECT, ObjectGuid::Empty);
        me->SetUInt32Value(UNIT_CHANNEL_SPELL, 0);
        if (me->HasUnitState(UNIT_STATE_ROOT))
            me->SetControlled(false, UNIT_STATE_ROOT);
        if (me->IsAlive())
        {
            me->SetReactState(REACT_AGGRESSIVE);
            if (_engaged)
                if (Unit* victim = me->SelectVictim())
                    AttackStart(victim);
        }
        Log("gun-end", Acore::StringFormat("why={} channeled={} swept={} tag={}", why, channeled ? 1 : 0,
            _channelSwept, uint32(TAG_SWEPT)));
    }

    // ---- Mine, Not Yours (heroic) ----------------------------------------------------------------------------------

    void FireBeacon()
    {
        std::vector<Player*> const picked = PickOnLedge(1);
        if (picked.empty())
        {
            Log("beacon-none", "nobody on the ledge");
            return;
        }
        Player* marked = picked.front();
        EndBeacon("replaced");
        ++_beacons;
        Talk(TEXT_BEACON, marked);
        me->CastSpell(marked, SPELL_BEACON, true);
        _beaconGuid = marked->GetGUID();
        _beaconEndAt = _now + Tune::kBeaconMs;
        DungeonKit::MineDigSpec dig;
        dig.withinYd = Tune::kDigWithinYd;
        dig.zBand = Tune::kMineZBandYd;
        dig.speed = Tune::kDigSpeed;
        dig.duration = Ms(Tune::kBeaconMs);
        dig.armedOnly = true;
        dig.stopYd = 0.f;                   // onto them: the trigger trips within 3 yd
        dig.step = Ms(Tune::kDigStepMs);
        dig.onMove = [](Creature* owner, uint32 id, Position const& to)
        {
            if (boss_tinkerer_gizlock_rework* ai = AIOf(owner))
                ai->OnMineMove(id, to);
        };
        dig.onEnd = [](Creature* owner)
        {
            if (boss_tinkerer_gizlock_rework* ai = AIOf(owner))
                ai->OnDigEnd();
        };
        uint32 const diggers = _field.Dig(me, marked, std::move(dig));
        Log("beacon", Acore::StringFormat("count={} tag={} marked={} diggers={} live={}", _beacons, uint32(TAG_DIG),
            marked->GetName(), diggers, LiveMines()));
    }

    void EndBeacon(char const* why)
    {
        if (_beaconGuid.IsEmpty())
            return;
        if (Player* marked = ObjectAccessor::GetPlayer(*me, _beaconGuid))
            marked->RemoveAurasDueToSpell(SPELL_BEACON, me->GetGUID());
        _beaconGuid.Clear();
        _beaconEndAt = 0;
        if (_field.DigActive())
            _field.StopDig(me);
        Log("beacon-end", why);
    }

    // ---- cleanup ---------------------------------------------------------------------------------------------------

    void ClearPlayers()
    {
        if (Map* map = me->GetMap())
            for (auto const& ref : map->GetPlayers())
                if (Player* player = ref.GetSource())
                {
                    player->RemoveAurasDueToSpell(SPELL_BEACON, me->GetGUID());
                    player->RemoveAurasDueToSpell(SPELL_FLASH_SIGHT, me->GetGUID());
                }
    }

    // RB-1: everything of the pull in one place: the bars, the gun (root, channel look, cone), the beacon and its
    // dig, the landings and their circles, both mine sets and their looks, the stalkers, the auras on the players,
    // the clocks and the counters.
    void Cleanup(char const* why)
    {
        bool const was = _engaged;
        if (me->IsAlive())
            _bars.Cancel(me);
        _bars.Reset();
        EndGun(why);
        if (me->IsInWorld())
        {
            EndBeacon(why);
            for (Landing const& l : _landings)
                if (l.handle)
                    Mechanic::Cancel(me, l.handle);
            _mines.Clear(me);
            _field.Clear(me);
            _scenery.DespawnAll(me);
            ClearPlayers();
        }
        _landings.clear();
        _mineRecs.clear();
        _scenery.Clear();
        if (me->IsAlive() && me->HasReactState(REACT_PASSIVE))
            me->SetReactState(REACT_AGGRESSIVE);
        _engaged = false;
        _sweeping = false;
        _yelled = false;
        _now = 0;
        _shootAt = 0;
        _flashLandAt = 0;
        _glowUntil = 0;
        _beaconEndAt = 0;
        _lastYellAt = 0;
        _gunFacing = 0.f;
        _sentFacing = 0.f;
        _channelSwept = 0;
        _bombs = 0;
        _flashes = 0;
        _guns = 0;
        _beacons = 0;
        _laid = 0;
        _blasts = 0;
        _tripped = 0;
        _swept = 0;
        _chained = 0;
        _nearHim = 0;
        if (was)
            DungeonKit::LogMechanic(kLogDungeon, kKey, "cleanup", why);
    }

    DungeonKit::ArenaGuard _arena;
    Arena _room;
    BossMechanics::SpotBounds _bounds;
    DungeonKit::BarLatch _bars{ kLogDungeon, kKey };    // rule 86: Bomb, Flash Bomb, the gun's wind-up
    DungeonKit::TwoRingMines _mines;                    // normal: cap 16, two registry mechanics a mine
    DungeonKit::MineField _field;                       // heroic: ONE ZoneSet however many (section 7 #8 A)
    MaraudonShared::SummonSet _scenery;                 // the mines' looks and the blast stalkers
    Beats _beats;
    std::vector<Landing> _landings;
    std::vector<MineRec> _mineRecs;                     // in laying order (the oldest first)
    GunPhase _gunPhase = GunPhase::Idle;
    MechanicHandle _gunCone;
    ObjectGuid _gunTarget;
    ObjectGuid _beaconGuid;
    uint32 _now = 0;                                    // ms since the pull: every timer of the fight
    uint32 _shootAt = 0;
    uint32 _flashLandAt = 0;
    uint32 _glowUntil = 0;
    uint32 _beaconEndAt = 0;
    uint32 _gunPhaseEnd = 0;
    uint32 _lastYellAt = 0;
    float _gunFacing = 0.f;
    float _sentFacing = 0.f;
    uint32 _channelSwept = 0;
    uint32 _bombs = 0;
    uint32 _flashes = 0;
    uint32 _guns = 0;
    uint32 _beacons = 0;
    uint32 _laid = 0;
    uint32 _blasts = 0;
    uint32 _tripped = 0;
    uint32 _swept = 0;
    uint32 _chained = 0;
    uint32 _nearHim = 0;
    bool _heroic = false;
    bool _engaged = false;
    bool _sweeping = false;                             // a Sweep's Detonate is running: its blasts are the flame's
    bool _yelled = false;
};

// ---------------------------------------------------------------------------------------------------------------------
// `.dbtest mara gizlock <subcommand>`
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    boss_tinkerer_gizlock_rework* GizlockAI(ChatHandler* handler)
    {
        Creature* boss = MaraudonTest::FindBoss(handler, Gizlock::kEntry);
        if (!boss)
            return nullptr;
        auto* ai = boss_tinkerer_gizlock_rework::AIOf(boss);
        if (!ai)
            handler->SendErrorMessage("Tinkerer Gizlock does not run boss_tinkerer_gizlock_rework.");
        return ai;
    }

    bool Fire(ChatHandler* handler, int32 action, char const* what)
    {
        boss_tinkerer_gizlock_rework* ai = GizlockAI(handler);
        if (!ai)
            return false;
        if (!ai->GetData(DATA_TEST_ENGAGED))
        {
            handler->SendErrorMessage("Tinkerer Gizlock is not in combat: pull him first.");
            return false;
        }
        ai->DoAction(action);
        handler->PSendSysMessage("gizlock {}: fired. {}", what, ai->DescribeState());
        return true;
    }

    bool HandleInfo(ChatHandler* handler)
    {
        return MaraudonTest::ShowBossInfo(handler, Gizlock::kEntry, SLOT_GIZLOCK);
    }

    bool HandleState(ChatHandler* handler)
    {
        boss_tinkerer_gizlock_rework* ai = GizlockAI(handler);
        if (!ai)
            return false;
        handler->PSendSysMessage("gizlock: {}", ai->DescribeState());
        return true;
    }

    bool HandleBomb(ChatHandler* handler) { return Fire(handler, ACTION_TEST_BOMB, "bomb"); }
    bool HandleFlash(ChatHandler* handler) { return Fire(handler, ACTION_TEST_FLASH, "flash bomb"); }
    bool HandleGun(ChatHandler* handler) { return Fire(handler, ACTION_TEST_GUN, "goblin dragon gun"); }
    bool HandleBeacon(ChatHandler* handler) { return Fire(handler, ACTION_TEST_BEACON, "mine, not yours (heroic)"); }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info",   HandleInfo,   SEC_GAMEMASTER, Console::No },
            { "state",  HandleState,  SEC_GAMEMASTER, Console::No },
            { "bomb",   HandleBomb,   SEC_GAMEMASTER, Console::No },
            { "flash",  HandleFlash,  SEC_GAMEMASTER, Console::No },
            { "gun",    HandleGun,    SEC_GAMEMASTER, Console::No },
            { "beacon", HandleBeacon, SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_tinkerer_gizlock_rework()
{
    RegisterDungeonReworkCreatureAI(boss_tinkerer_gizlock_rework, MaraudonRework::kInstanceScriptName);
    MaraudonTest::RegisterBoss(kKey, TestCommands());
}
