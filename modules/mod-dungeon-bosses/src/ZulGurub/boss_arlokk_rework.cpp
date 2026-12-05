/*
 * mod-dungeon-bosses, Zul'Gurub D5: High Priestess Arlokk (boss_arlokk_rework; creature 14515), The Marked and the
 * Unseen (SPEC docs/dungeons/zul-gurub-rework.md "## High Priestess Arlokk", AR1-AR12 and AR18, rulings 16, 99-107;
 * HANDOFF section 3.7.5, section 7 #8 A, #18 A, Df-26). The raid boss frame (DungeonKit::RaidBossAI) owns the count,
 * the health per player, the test knobs, the pull and kill lines, the loot count and the one end order; this file runs
 * her fight on one 45 s cycle. Every number is ArlokkLogic.h's.
 *
 *   AR1  Mark            every cycle's start: 1 per 20, never her tank (nor the other tank while enough others
 *                        stand), "Feast on $n, my pretties!"; it lasts the cycle
 *   AR2  the hunt        at 30 s she turns panther and vanishes: hidden (raid-wide, no hint) at a spot at least 25 yd
 *                        from every Mark; found by any player within 8 yd (a 0.5 s check, and the bots' honest sweep:
 *                        BM-Z2 Search over fixed points, cancelled once she is found, on heroic once her clones are
 *                        too or at the lanes' lock); found, the raid sees her, her
 *                        pose, the emote and the strike's marker, and she can be hit; not found, no marker, and no
 *                        damage reaches her
 *   AR3  Ravage          the strike, one of three at random, on every Mark 15 s after the vanish: 15% a player (the
 *                        clamped held count) split among the players within 8 yd of the Mark (the bots' Stack)
 *   AR4  Scatter         10 yd on the Mark: 60% (H 100%) to everyone in it but the Marks; the Mark 30%
 *   AR5  Pounce          from her through the Mark and 10 yd past, 8 yd wide: 70% (H 100%) but the Marks; the Mark
 *                        30%; the lane follows the Mark until 2 s before, then locks (as the clones'; question 3)
 *   AR6  the pack        through her 30 s, 1 Zulian Prowler per 4 (H 1 per 3) a cycle, one more each cycle, from the
 *                        two sides at a walk; no threat list, they hunt the Mark; seen only once a player is within
 *                        3 yd (KT-R SeenNear, raid-wide, latched); an unseen one Ambushes the Mark for 50% (H 100%), a
 *                        seen one bites for 10%; the bots' screen ring (BM-Z2 Screen) on each Mark, seen ones first
 *   AR7  Gouge           15 s into a cycle: her tank 2 s stunned and Exposed (armor -50%, 30 s); the bots' swap event
 *   AR8  the gongs       the stock Gong of Bethekk 180526 (her summon) and the floor gong 301425 (section 7 #18 A):
 *                        each once every 2 min, 5 s in which everything unseen in the room is seen (a found Arlokk
 *                        stays found); a bot 3 s within reach rings one
 *   AR9  Pain            the stock Shadow Word: Pain 24212 on her tank every 6 s as the troll (dispel list)
 *   AR10 clones (H)      1 per 10 hide with her; each readies a Shadow Pounce, 6 yd from the clone through its Mark to
 *                        the far wall, 100% Shadow, the Marks immune; found the same way; a lane shows once found
 *   AR11 Leap (H)        10 and 25 s into a cycle she leaves her tank: 1.5 s, 8 yd on the Mark, 70% and a bleed, the
 *                        Mark spared
 *   AR12 Burst (H)       a dying prowler swells and bursts 2 s later: 6 yd, 40% Shadow
 *   AR18 hard enrage     6:30 (the hard mode's hook: 8:00): +300% damage done
 *
 * The hard mode (D5H, Bethekk) fights on this AI through ArlokkFight.h. `.dbtest zg arlokk <subcommand>` fires one
 * mechanic now (the table at the end). The gong script (go_zg_gong_of_bethekk) is bound by the D5 rev to the stock
 * gong and the floor gong.
 *
 * Mirrored stock code (AGENTS.md credit rule): the gong summoning her at the stock summon spot, her walk home under
 * evade, the panther form with the daggers off and back, Gouge and Shadow Word: Pain on her tank, the prowlers from the
 * Zul'Gurub Panther Triggers' two sides and the yells are src/server/scripts/EasternKingdoms/ZulGurub/boss_arlokk.cpp's
 * behavior (git blame -w: Yehonal, Nefertumm, Kargatum, Maelthyr, Francesco Borzi, UltraNix, Tereneckla, Kitzunu,
 * Winfidonarleyan, IntelligentQuantum, Skjalf and one more AzerothCore contributor), rewritten on the raid frame.
 * The stock threat reset is dropped (ruling 16). Nothing else is mirrored.
 */

#include "ArenaGuard.h"
#include "ArlokkFight.h"
#include "ArlokkLogic.h"
#include "Chat.h"
#include "ChatCommand.h"
#include "Creature.h"
#include "CreatureScript.h"
#include "DungeonKit.h"
#include "DungeonKitArena.h"
#include "DungeonKitRaid.h"
#include "DungeonKitRaidUnits.h"
#include "GameObject.h"
#include "GameObjectAI.h"
#include "InstanceScript.h"
#include "Map.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "Random.h"
#include "ScriptedCreature.h"
#include "SpellInfo.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include "WorldSession.h"
#include "ZulGurubKit.h"
#include "ZulGurubRework.h"
#include "ZulGurubTestCommand.h"
#include <algorithm>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using namespace Acore::ChatCommands;
using namespace ZulGurubRework;
using namespace ZgArlokk;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;

// ---- the hard mode's registration (ArlokkFight.h) ------------------------------------------------------------------

namespace
{
    struct HardModeRegistration
    {
        ArlokkHardModeFactory factory;
        uint32 healthPerPlayer = 0;
    };

    HardModeRegistration& Registration()
    {
        static HardModeRegistration registration;
        return registration;
    }
}

namespace ZgArlokk
{
    void RegisterArlokkHardMode(ArlokkHardModeFactory factory, uint32 healthPerPlayer)
    {
        Registration().factory = std::move(factory);
        Registration().healthPerPlayer = healthPerPlayer;
    }

    bool HasArlokkHardMode()
    {
        return static_cast<bool>(Registration().factory);
    }

    uint32 ArlokkHardModeHealthPerPlayer()
    {
        return HasArlokkHardMode() ? Registration().healthPerPlayer : 0;
    }

    std::unique_ptr<ArlokkHardMode> CreateArlokkHardMode(Creature* boss)
    {
        return HasArlokkHardMode() ? Registration().factory(boss) : nullptr;
    }
}

namespace
{
    uint32 constexpr kNever = std::numeric_limits<uint32>::max();
    // The raid's loot (WP L-1): max(1, floor(held / 5)) distinct items of this pool at OnKill, the Normal pool or the
    // Heroic pool (reference_loot_template; apps/dbc-tools/source/items/zul_gurub_loot.py).
    uint32 constexpr kLootListNormal = 1700910;
    uint32 constexpr kLootListHeroic = 1700911;
    uint8 constexpr kSchoolPhysical = 0;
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

    char const* PhaseName(Phase phase)
    {
        return phase == Phase::Hunt ? "hunt" : "troll";
    }

    uint8 FoundText(Strike s)
    {
        switch (s)
        {
            case Strike::Ravage: return TEXT_FOUND_RAVAGE;
            case Strike::Scatter: return TEXT_FOUND_SCATTER;
            case Strike::Pounce: return TEXT_FOUND_POUNCE;
        }
        return TEXT_FOUND_RAVAGE;
    }

    uint32 PoseSpell(Strike s)
    {
        switch (s)
        {
            case Strike::Ravage: return SPELL_POSE_RAVAGE;
            case Strike::Scatter: return SPELL_POSE_SCATTER;
            case Strike::Pounce: return SPELL_POSE_POUNCE;
        }
        return SPELL_POSE_RAVAGE;
    }

    std::vector<Position> PlazaOutline()
    {
        std::vector<Position> out;
        for (Spot const& s : kPlaza)
            out.emplace_back(s.x, s.y, kFloorZ);
        return out;
    }

    // The plaza (NM 5): the bots' bounds, the floor check of every spot the script picks.
    BossMechanics::SpotBounds const& Plaza()
    {
        static BossMechanics::SpotBounds const bounds = BossMechanics::SpotBounds().Polygon(PlazaOutline(),
            kPlazaZMin, kPlazaZMax);
        return bounds;
    }

    DungeonKit::Arena PlazaArena()
    {
        std::vector<DungeonKit::Vec2> points;
        for (Spot const& s : kPlaza)
            points.push_back(DungeonKit::Vec2{ s.x, s.y });
        return DungeonKit::Arena(DungeonKit::ArenaRegion::Polygon(std::move(points), kPlazaZMin, kPlazaZMax));
    }

    Spot SpotOf(Position const& p)
    {
        return Spot{ p.GetPositionX(), p.GetPositionY() };
    }

    // Everyone but a Mark (the strikes' and the clones' lanes spare the Marks; the search and the screen leave them
    // out). Players only (pets are not the hunted).
    BossMechanics::Eligibility NotMarked()
    {
        BossMechanics::Eligibility e;
        e.excludeAuras = { SPELL_MARK };
        e.playersOnly = true;
        return e;
    }

    // What the registry's callbacks hand the update (RB-19: never act inside a resolve callback; guids only).
    struct HitQueue
    {
        uint32 fight = 0;
        std::vector<std::pair<uint64, uint64>> finds;   // (hidden, finder), the BM sweep's
    };

    struct Clone
    {
        ObjectGuid guid;
        Spot at;
        std::size_t mark = 0;
        bool found = false;
        MechanicHandle lane;
        Spot lockPoint;
        bool locked = false;
    };

    struct Leap
    {
        ObjectGuid target;
        uint32 jumpAt = 0;
        uint32 landAt = 0;
        bool jumped = false;
        MechanicHandle circle;
    };

    struct Burst
    {
        ObjectGuid stalker;
        uint32 burstAt = 0;
    };

    struct Gong
    {
        ObjectGuid guid;
        uint32 entry = 0;
        std::optional<uint32> lastRing;
        std::map<ObjectGuid, uint32> dwell;     // bots within reach: ms there
    };

    // Everything one fight owns (RB-1: reset as one value at the pull and at the end; nothing is saved, RB-2).
    struct FightState
    {
        uint32 cycle = 0;
        uint32 cycleStart = 0;
        Phase phase = Phase::Troll;
        bool suspended = false;                 // D5H's phase 2: no D5 beat

        std::vector<ObjectGuid> marks;
        std::vector<Position> markLast;         // each Mark's last known spot (a dead Mark's strike lands there)
        std::vector<MechanicHandle> screens;

        // the troll window
        uint32 painAt = kNever;
        bool gouged = false;
        uint32 leapsStarted = 0;
        std::vector<Leap> leaps;
        std::vector<uint32> packTimes;          // fight ms
        std::size_t packNext = 0;

        // the hunt
        Strike strike = Strike::Ravage;
        std::optional<Strike> forcedStrike;     // `.dbtest zg arlokk strike`
        bool found = false;
        ObjectGuid foundBy;
        uint32 foundAt = 0;
        Position hide;
        uint32 strikeAt = kNever;
        uint32 lockAt = kNever;
        bool locked = false;
        std::vector<Spot> lockPoints;           // per Mark, from the lock
        std::vector<float> pounceLength;        // per Mark: her lane's length (as drawn, or from the lock)
        std::vector<MechanicHandle> strikeShapes;
        MechanicHandle search;
        uint32 nextFindCheck = 0;
        uint32 nextPose = kNever;
        std::vector<Clone> clones;

        // the gongs' reveal
        uint32 revealUntil = 0;
        std::vector<ObjectGuid> revealed;       // prowlers the gong showed (hidden again at its end)

        std::vector<Gong> gongs;
        std::vector<Burst> bursts;
        std::map<ObjectGuid, uint32> prowlerMark;
        uint32 nextSide = 0;
        uint32 prowlerSerial = 0;

        uint32 enrageAt = Tune::kEnrageMs;
        bool enraged = false;

        std::vector<MechanicHandle> tracked;
        std::vector<ObjectGuid> trackedSummons;

        // counts (the kill line, `.dbtest zg arlokk state`; SIM and the clears read the per-mechanic lines)
        uint32 hunts = 0;
        uint32 finds = 0;
        uint32 unfound = 0;
        uint32 strikes[kStrikeCount] = { 0, 0, 0 };
        uint32 prowlers = 0;
        uint32 prowlersKilled = 0;
        uint32 ambushes = 0;
        uint32 bites = 0;
        uint32 burstCount = 0;
        uint32 gongRings = 0;
        uint32 leapCount = 0;
        uint32 gouges = 0;
        uint32 clonesFound = 0;
    };
}

struct boss_arlokk_rework : public DungeonKit::RaidBossAI, public ArlokkFight
{
    explicit boss_arlokk_rework(Creature* creature)
        : RaidBossAI(creature, kSlot, MakeSpec()), _queue(std::make_shared<HitQueue>())
    {
        _arena.Configure(PlazaArena(), DungeonKit::LeashPreset(std::string(kLogDungeon) + " arlokk arena"));
        _seen.onShown = [this](Creature* unit, Player* by)
        {
            if (unit && by)
                unit->CastSpell(unit, SPELL_FOUND_LOOK, true);
            Log("prowler", Acore::StringFormat("seen by={}", by ? by->GetName() : std::string("gong")));
        };
    }

    static DungeonKit::RaidBossSpec MakeSpec()
    {
        DungeonKit::RaidBossSpec spec;
        spec.dungeon = kLogDungeon;
        spec.key = kKey;
        spec.healthPerPlayer = Tune::kHealthPerPlayer;
        spec.heroicHealthPerPlayer = Tune::kHeroicHealthPerPlayer;
        // The players' auras of the fight (stripped map-wide at its end by the frame).
        spec.fightAuras = { SPELL_MARK, SPELL_GOUGE, SPELL_EXPOSED, SPELL_LEAP_BLEED, kStockShadowWordPain };
        return spec;
    }

    static boss_arlokk_rework* Of(Unit* unit)
    {
        Creature* c = unit ? unit->ToCreature() : nullptr;
        if (!c || c->GetEntry() != kEntry || !c->IsAIEnabled)
            return nullptr;
        return dynamic_cast<boss_arlokk_rework*>(c->AI());
    }

    // Arlokk of `obj`'s instance (her slot's guid), fighting or not; nullptr when she is not on the map.
    static boss_arlokk_rework* OfInstance(WorldObject const* obj)
    {
        InstanceScript* instance = obj ? ZulGurubKit::ZgInstance(obj) : nullptr;
        if (!instance)
            return nullptr;
        return Of(ObjectAccessor::GetCreature(*obj, instance->GetGuidData(kSlot)));
    }

    // The fighting Arlokk of `obj`'s instance, else nullptr.
    static boss_arlokk_rework* InInstanceOf(WorldObject const* obj)
    {
        boss_arlokk_rework* ai = OfInstance(obj);
        return ai && ai->InFight() ? ai : nullptr;
    }

    // Df-8, rule 32: the offering latched by the instance at this pull (heroic only; the frame ANDs it with heroic).
    bool IsHardModePull() const override
    {
        return ZulGurubKit::IsHardModePull(me, kSlot);
    }

    uint32 HealthPerPlayer() const override
    {
        if (HardMode() && ArlokkHardModeHealthPerPlayer())
            return ArlokkHardModeHealthPerPlayer();
        return RaidBossAI::HealthPerPlayer();
    }

    // ---- ArlokkFight -----------------------------------------------------------------------------------------------

    Creature* Arlokk() override { return me; }
    bool Heroic() const override { return RaidBossAI::Heroic(); }
    ArlokkHardMode* ActiveHardMode() override { return InFight() ? _hm.get() : nullptr; }
    uint32 FightMs() const override { return RaidBossAI::FightMs(); }
    uint32 Held() const override { return RaidBossAI::Held(); }
    uint32 Targets(uint32 perK) const override { return RaidBossAI::Targets(perK); }
    uint32 Cycle() const override { return _f.cycle; }
    uint32 CycleMs() const override { return FightMs() > _f.cycleStart ? FightMs() - _f.cycleStart : 0; }
    Phase CurrentPhase() const override { return _f.phase; }
    bool Found() const override { return _f.found; }
    std::vector<ObjectGuid> Marks() const override { return _f.marks; }
    BossMechanics::SpotBounds const& PlazaBounds() const override { return Plaza(); }
    bool KitSuspended() const override { return _f.suspended; }

    std::vector<ObjectGuid> Prowlers() const override
    {
        std::vector<ObjectGuid> out;
        for (auto const& [guid, mark] : _f.prowlerMark)
            out.push_back(guid);
        return out;
    }

    std::vector<Player*> FightPlayers() override
    {
        std::vector<Player*> out;
        for (auto const& ref : me->GetMap()->GetPlayers())
        {
            Player* p = ref.GetSource();
            if (!p || !p->IsInWorld() || !p->IsAlive() || p->IsGameMaster())
                continue;
            if (!InPlaza(p->GetPositionX(), p->GetPositionY(), p->GetPositionZ()))
                continue;
            out.push_back(p);
        }
        return out;
    }

    Creature* SpawnProwler(char const* why) override
    {
        uint32 const side = _f.nextSide++ % 2;
        Spot const& s = (side ? kEntryWest : kEntryEast)[urand(0, uint32(kEntryPointsPerSide - 1))];
        // Facing into the plaza (east side faces west, +y; the west side faces east).
        Position const at(s.x, s.y, FloorZ(s.x, s.y), side ? 4.71f : 1.57f);
        Creature* prowler = me->SummonCreature(NPC_PROWLER, at, TEMPSUMMON_CORPSE_TIMED_DESPAWN, 5000);
        if (!prowler)
        {
            Log("pack", Acore::StringFormat("refused why={}", why));
            return nullptr;
        }
        Log("pack", Acore::StringFormat("prowler n={} side={} why={}", _f.prowlers, side ? "west" : "east", why));
        return prowler;
    }

    uint32 DespawnPack(bool burst, char const* why) override
    {
        uint32 n = 0;
        std::vector<ObjectGuid> const guids = Prowlers();
        for (ObjectGuid const& guid : guids)
        {
            Creature* c = me->GetMap()->GetCreature(guid);
            if (!c || !c->IsAlive())
                continue;
            ++n;
            if (burst)
                Unit::Kill(me, c);      // JustDied: ProwlerDied, the burst
            else
            {
                _seen.Remove(c, true);
                _f.prowlerMark.erase(guid);
                c->DespawnOrUnsummon();
            }
        }
        LogCycle("pack", Acore::StringFormat("cleared n={} burst={} why={}", n, burst ? 1 : 0, why));
        return n;
    }

    void EndHunt(char const* why) override
    {
        if (_f.phase != Phase::Hunt)
            return;
        CancelHuntShapes();
        DespawnClones();
        _f.found = false;
        _f.strikeAt = kNever;
        _f.lockAt = kNever;
        _f.nextPose = kNever;
        _f.revealUntil = 0;
        BackToTroll(nullptr);
        _f.phase = Phase::Troll;
        LogCycle("hunt", Acore::StringFormat("ended why={}", why));
    }

    void SuspendKit(bool suspend, char const* why) override
    {
        if (_f.suspended == suspend)
            return;
        _f.suspended = suspend;
        if (suspend)
        {
            for (MechanicHandle h : _f.screens)
                Mechanic::Cancel(me, h);
            _f.screens.clear();
            for (Leap const& l : _f.leaps)
                if (l.circle)
                    Mechanic::Cancel(me, l.circle);
            _f.leaps.clear();
            _f.packTimes.clear();
            _f.packNext = 0;
        }
        else
            StartCycle(_f.cycle + 1, FightMs());
        LogCycle("kit", Acore::StringFormat("suspended={} why={}", suspend ? 1 : 0, why));
    }

    void ClearMarks(char const* why) override
    {
        if (_f.marks.empty())
            return;
        for (ObjectGuid const& guid : _f.marks)
            if (Player* p = ObjectAccessor::GetPlayer(*me, guid))
                p->RemoveAurasDueToSpell(SPELL_MARK, me->GetGUID());
        Log("mark", Acore::StringFormat("cleared n={} why={}", _f.marks.size(), why));
        _f.marks.clear();
        _f.markLast.clear();
    }

    void Track(MechanicHandle handle) override { if (handle) _f.tracked.push_back(handle); }
    void TrackSummon(Creature* summon) override { if (summon) _f.trackedSummons.push_back(summon->GetGUID()); }

    void RefreshDescriptor() override
    {
        BossMechanics::Descriptor d;
        // AR9: Shadow Word: Pain is Magic, on the dispel list.
        d.dispels.emplace_back(kStockShadowWordPain, 1);
        // AR6: seen prowlers die first (an unseen one cannot be targeted).
        d.targets.emplace_back(uint32(NPC_PROWLER), int8(1), BossMechanics::Who::Dps);
        // AR7: the swap on Gouge only (Mechanic::TauntSwapNow at the Gouge); 0 = events only.
        d.tauntSwaps.emplace_back(uint32(kEntry), uint32(SPELL_EXPOSED), uint8(0));
        if (_hm)
            _hm->ConfigureDescriptor(*this, d);
        Mechanic::Describe(me, std::move(d));
    }

    void Say(uint8 group, WorldObject const* target = nullptr) override { Talk(group, target); }

    void Log(char const* mechanic, std::string const& detail = {}) override
    {
        RaidBossAI::Log(mechanic, detail);
    }

    // ---- the prowlers' and the gongs' calls -------------------------------------------------------------------------

    // AR6: who a prowler hunts: its Mark, else the nearest living Mark, else the nearest fighting player.
    Unit* ProwlerTarget(Creature* prowler)
    {
        if (!prowler || !InFight())
            return nullptr;
        std::vector<Player*> marks;
        for (ObjectGuid const& guid : _f.marks)
            if (Player* p = ObjectAccessor::GetPlayer(*me, guid))
                if (p->IsAlive() && p->IsInMap(me) && InPlaza(p->GetPositionX(), p->GetPositionY(), p->GetPositionZ()))
                    marks.push_back(p);
        if (!marks.empty())
        {
            auto it = _f.prowlerMark.find(prowler->GetGUID());
            std::size_t const want = it != _f.prowlerMark.end() ? it->second : 0;
            ObjectGuid const own = _f.marks[want % _f.marks.size()];
            for (Player* p : marks)
                if (p->GetGUID() == own)
                    return p;
            return Nearest(prowler, marks);
        }
        return Nearest(prowler, FightPlayers());
    }

    bool ProwlerShown(Creature* prowler) const
    {
        return prowler && _seen.IsShown(prowler->GetGUID());
    }

    // AR6: an unseen prowler reached its target: the Ambush, and it is seen from now on.
    void ProwlerAmbushed(Creature* prowler, Unit* target)
    {
        if (!InFight() || !prowler)
            return;
        _seen.Force(prowler, true);
        _f.revealed.erase(std::remove(_f.revealed.begin(), _f.revealed.end(), prowler->GetGUID()), _f.revealed.end());
        ++_f.ambushes;
        LogCycle("ambush", Acore::StringFormat("target={} n={}", target ? target->GetName() : std::string("-"),
            _f.ambushes));
    }

    void ProwlerBit()
    {
        ++_f.bites;
    }

    // AR6 / AR12: a prowler died: off the books; on heroic its Shadow Burst.
    void ProwlerDied(Creature* prowler)
    {
        if (!InFight() || !prowler)
            return;
        Position const at = prowler->GetPosition();
        _seen.Remove(prowler, true);
        _f.prowlerMark.erase(prowler->GetGUID());
        ++_f.prowlersKilled;
        if (RaidBossAI::Heroic())
            StartBurst(at);
        LogCycle("prowler", Acore::StringFormat("died n={} alive={}", _f.prowlersKilled, _f.prowlerMark.size()));
        if (_hm)
            _hm->OnProwlerDied(*this, prowler, at);
    }

    // AR8: a gong rung in the fight (a player's click or a bot's 3 s in reach). False: on its cooldown.
    bool RingGong(GameObject* go, Player* by, bool bot)
    {
        if (!InFight() || !go)
            return false;
        uint32 const now = FightMs();
        Gong* gong = GongOf(go);
        if (!gong || !GongReady(gong->lastRing, now))
            return false;
        gong->lastRing = now;
        gong->dwell.clear();
        go->SendCustomAnim(0);
        go->SetGameObjectFlag(GO_FLAG_NOT_SELECTABLE);
        ++_f.gongRings;
        Talk(TEXT_GONG);
        Reveal(now);
        LogCycle("gong", Acore::StringFormat("entry={} by={} bot={} n={} phase={} found={}", go->GetEntry(),
            by ? by->GetName() : std::string("-"), bot ? 1 : 0, _f.gongRings, PhaseName(_f.phase), _f.found ? 1 : 0));
        return true;
    }

    // ---- `.dbtest zg arlokk <mechanic>` -----------------------------------------------------------------------------

    bool TestMark() { return InFight() && _f.phase == Phase::Troll && !_f.suspended && (PickMarks(), true); }
    bool TestGouge() { return InFight() && _f.phase == Phase::Troll && (Gouge(), true); }
    bool TestPack() { return InFight() && SpawnProwler("test") != nullptr; }
    bool TestVanish() { return InFight() && _f.phase == Phase::Troll && !_f.suspended && Vanish(FightMs(), true); }
    bool TestFind()
    {
        if (!InFight() || _f.phase != Phase::Hunt || _f.found)
            return false;
        HerFound(nullptr, FightMs());
        return true;
    }
    bool TestLeap()
    {
        return InFight() && _f.phase == Phase::Troll && RaidBossAI::Heroic() && StartLeap(_f.leapsStarted, FightMs());
    }
    bool TestEnrage() { return InFight() && !_f.enraged && (HardEnrage(), true); }
    bool TestReveal() { return InFight() && (Reveal(FightMs()), true); }

    // The next strike (in a hunt not yet found: this one).
    bool TestStrike(Strike s)
    {
        if (!InFight())
            return false;
        _f.forcedStrike = s;
        if (_f.phase == Phase::Hunt && !_f.found)
            _f.strike = s;
        return true;
    }

    bool TestGong(uint32 entry)
    {
        if (!InFight())
            return false;
        GameObject* go = me->FindNearestGameObject(entry, 150.f);
        return go && RingGong(go, nullptr, false);
    }

    void PrintState(ChatHandler* handler)
    {
        uint32 const now = FightMs();
        handler->PSendSysMessage("arlokk: {} fight {}s cycle {} ({}s in) phase {} held {} heroic {} hardmode {} hp "
            "{:.1f}% suspended {}", InFight() ? "in" : "out of", now / 1000, _f.cycle, CycleMs() / 1000,
            PhaseName(_f.phase), Held(), RaidBossAI::Heroic() ? 1 : 0, HardMode() ? 1 : 0, me->GetHealthPct(),
            _f.suspended ? 1 : 0);
        std::string marks;
        for (ObjectGuid const& guid : _f.marks)
        {
            Player* p = ObjectAccessor::GetPlayer(*me, guid);
            marks += (marks.empty() ? "" : ", ") + (p ? p->GetName() : guid.ToString());
        }
        handler->PSendSysMessage("arlokk: marks [{}] screens {} pain {} gouge {} pack {}/{} leaps {} enrage {}",
            marks, _f.screens.size(), Until(_f.painAt, now), _f.gouged ? "done" : "due", _f.packNext,
            _f.packTimes.size(), _f.leapsStarted, _f.enraged ? std::string("on") : Until(_f.enrageAt, now));
        handler->PSendSysMessage("arlokk: hunt strike {} found {} strike in {} lock {} clones {} search {} reveal {}",
            StrikeName(_f.strike), _f.found ? 1 : 0, Until(_f.strikeAt, now), _f.locked ? "done" : Until(_f.lockAt,
            now), _f.clones.size(), _f.search ? 1 : 0, _f.revealUntil ? Until(_f.revealUntil, now) : "-");
        std::string gongs;
        for (Gong const& g : _f.gongs)
            gongs += Acore::StringFormat("{}{}={}", gongs.empty() ? "" : " ", g.entry, g.lastRing ?
                (GongReady(g.lastRing, now) ? std::string("ready") : Until(*g.lastRing + Tune::kGongCooldownMs,
                now)) : std::string("ready"));
        handler->PSendSysMessage("arlokk: gongs [{}] prowlers alive {} (seen {})", gongs, _f.prowlerMark.size(),
            SeenProwlers());
        handler->PSendSysMessage("arlokk: hunts {} found {} unfound {} ravage {} scatter {} pounce {} prowlers {} "
            "killed {} ambushes {} bites {} bursts {} gongs {} leaps {} gouges {} clones found {}", _f.hunts, _f.finds,
            _f.unfound, _f.strikes[0], _f.strikes[1], _f.strikes[2], _f.prowlers, _f.prowlersKilled, _f.ambushes,
            _f.bites, _f.burstCount, _f.gongRings, _f.leapCount, _f.gouges, _f.clonesFound);
        if (_hm)
            handler->PSendSysMessage("arlokk: hard mode {}", _hm->StateLine());
        handler->PSendSysMessage("arlokk: {}", StateLine());
    }

protected:
    // Stock boss_arlokk Reset: home is the stock home (she is summoned at the far end by the gong) and she walks there
    // passive (no aggro on the way: MoveTargetedHome alone sets no evade unit state, R-PRI-B m3), aggressive again in
    // JustReachedHome. The stock JustReachedHome despawn is gone (FS flag 19): after a wipe she stands at home for a
    // free re-pull.
    void OnReset() override
    {
        me->SetHomePosition(kArlokkHome.x, kArlokkHome.y, kArlokkHome.z, kArlokkHome.o);
        me->SetVisible(true);
        me->SetReactState(REACT_AGGRESSIVE);
        SetDaggers(true);
        if (!me->IsInEvadeMode() && me->IsAlive() && me->GetExactDist2d(kArlokkHome.x, kArlokkHome.y) > 2.f)
        {
            me->SetReactState(REACT_PASSIVE);
            me->SetWalk(false);
            me->GetMotionMaster()->MoveTargetedHome();
        }
    }

    void JustReachedHome() override
    {
        RaidBossAI::JustReachedHome();
        me->SetReactState(REACT_AGGRESSIVE);
    }

    void OnPull(Unit* /*who*/) override
    {
        me->SetReactState(REACT_AGGRESSIVE);    // a pull on her passive walk home (OnReset) fights back
        _f = FightState{};
        _seen.Clear(me, true);
        ++_serial;
        _queue->fight = _serial;
        _queue->finds.clear();
        _arena.Engage(me);

        if (HardMode())
        {
            _hm = CreateArlokkHardMode(me);
            if (!_hm)
                Log("hardmode", "warning=no-factory running=heroic");
        }
        _f.enrageAt = _hm ? _hm->EnrageMs(*this) : Tune::kEnrageMs;

        Talk(TEXT_PULL);
        FindGongs();
        RefreshDescriptor();
        StartCycle(0, 0);
        bool const heroic = RaidBossAI::Heroic();
        Log("plan", Acore::StringFormat("marks={} pack={} (+{} a cycle, cap {}) screen={} clones={} leaps={} "
            "enrage={}s gongs={} hm={}", MarkCount(Clamped()), PackCount(Clamped(), heroic, 0),
            Tune::kPackGrowthPerCycle, Tune::kPackCap, ScreenSlots(Clamped(), MarkCount(Clamped())),
            heroic ? CloneCount(Clamped()) : 0, heroic ? 2 : 0, _f.enrageAt / 1000, _f.gongs.size(), _hm ? 1 : 0));
        if (_hm)
            _hm->OnEngage(*this);
    }

    void OnFightEnd(DungeonKit::Raid::FightEnd why) override
    {
        bool const died = why == DungeonKit::Raid::FightEnd::Kill;
        if (_hm)
            _hm->OnEnd(*this, died);
        CancelHuntShapes();
        for (MechanicHandle h : _f.screens)
            Mechanic::Cancel(me, h);
        for (Leap const& l : _f.leaps)
            if (l.circle)
                Mechanic::Cancel(me, l.circle);
        for (MechanicHandle h : _f.tracked)
            Mechanic::Cancel(me, h);
        DespawnClones();
        for (Burst const& b : _f.bursts)
            if (Creature* s = me->GetMap()->GetCreature(b.stalker))
                s->DespawnOrUnsummon();
        for (ObjectGuid const& guid : _f.trackedSummons)
            if (Creature* summon = me->GetMap()->GetCreature(guid))
                summon->DespawnOrUnsummon();
        _seen.Clear(me, true);
        me->SetVisible(true);
        me->SetReactState(REACT_AGGRESSIVE);
        me->RemoveAurasDueToSpell(SPELL_PANTHER_FORM);
        if (!died)
            me->RemoveAurasDueToSpell(SPELL_HARD_ENRAGE);
        SetDaggers(true);
        // The gongs: free again after a wipe; spent for good once she is dead (the instance keeps the stock gong
        // unselectable after a reload too).
        for (Gong const& g : _f.gongs)
            if (GameObject* go = me->GetMap()->GetGameObject(g.guid))
            {
                if (died)
                    go->SetGameObjectFlag(GO_FLAG_NOT_SELECTABLE);
                else
                    go->RemoveGameObjectFlag(GO_FLAG_NOT_SELECTABLE);
            }
        _arena.Reset();
        Log("end", Acore::StringFormat("why={} cycle={} phase={} hunts={} found={} unfound={} prowlers={} killed={} "
            "ambushes={} gongs={}", DungeonKit::Raid::FightEndName(why), _f.cycle, PhaseName(_f.phase), _f.hunts,
            _f.finds, _f.unfound, _f.prowlers, _f.prowlersKilled, _f.ambushes, _f.gongRings));
        _f = FightState{};
        _hm.reset();
        ++_serial;
        _queue->fight = _serial;
        _queue->finds.clear();
    }

    void OnKill(Unit* /*killer*/) override
    {
        Talk(TEXT_DEATH);
        AddLoot(Heroic() ? kLootListHeroic : kLootListNormal);  // rule 1: the one allowed loot add
    }

    std::string KillDetail() const override
    {
        return Acore::StringFormat("cycle={} hunts={} found={} prowlers={} gongs={}", _f.cycle, _f.hunts, _f.finds,
            _f.prowlers, _f.gongRings);
    }

    std::string PullDetail() const override
    {
        return Acore::StringFormat("marks={} pack={}", MarkCount(Clamped()),
            PackCount(Clamped(), RaidBossAI::Heroic(), 0));
    }

    // Prowlers fight with the raid in combat (no one-entry evade); clones and stalkers stay out of it.
    bool ZoneSummon(Creature* summon) const override
    {
        return summon && summon->GetEntry() == NPC_PROWLER;
    }

    void OnSummoned(Creature* summon) override
    {
        if (!summon)
            return;
        if (summon->GetEntry() == NPC_PROWLER)
        {
            ApplyAddHealth(summon, Tune::kProwlerHealth);
            _f.prowlerMark[summon->GetGUID()] = _f.prowlerSerial++ % std::max<std::size_t>(1, _f.marks.size());
            ++_f.prowlers;
            if (InFight())
                _seen.Add(summon, DungeonKit::Raid::RevealRule{ Tune::kProwlerSeenYd, 0, true });
        }
        if (_hm && InFight())
            _hm->OnSummoned(*this, summon);
    }

    void DamageTaken(Unit* attacker, uint32& damage, DamageEffectType type, SpellSchoolMask mask) override
    {
        RaidBossAI::DamageTaken(attacker, damage, type, mask);
        // AR2: hidden and not found, nothing reaches her (a DoT ticking on, a stray hit): she can be hit once found,
        // and while a gong shows her.
        if (InFight() && _f.phase == Phase::Hunt && !_f.found && !_f.revealUntil)
            damage = 0;
        if (_hm && InFight())
            _hm->OnDamageTaken(*this, attacker, damage);
    }

    void OnBeat() override
    {
        uint32 const now = FightMs();
        NoteMarks();
        if (!_f.enraged && now >= _f.enrageAt)
            HardEnrage();
        UpdateGongs(now);
        if (_hm)
            _hm->OnBeat(*this);
    }

    void UpdateFight(uint32 diff) override
    {
        if (!_arena.Update(me, diff))
            return;
        uint32 const now = FightMs();
        DrainQueue(now);
        _seen.Update(me, diff);
        UpdateReveal(now);
        UpdateBursts(now);
        if (_f.phase == Phase::Hunt)
            UpdateHunt(now);
        else
            UpdateTroll(now);
        if (_hm)
            _hm->OnUpdate(*this, diff);
        if (_f.phase == Phase::Troll && !me->HasUnitState(UNIT_STATE_JUMPING))
            DoMeleeAttackIfReady();
    }

private:
    // ---- the cycle --------------------------------------------------------------------------------------------------

    // A cycle starts at `startMs` (fight ms): the Marks, the screen, the pack's times, the troll window's beats.
    void StartCycle(uint32 cycle, uint32 startMs)
    {
        ClearMarks("cycle");
        _f.cycle = cycle;
        _f.cycleStart = startMs;
        _f.phase = Phase::Troll;
        _f.painAt = startMs + Tune::kPainFirstMs;
        _f.gouged = false;
        _f.leapsStarted = 0;
        _f.leaps.clear();
        _f.packTimes.clear();
        _f.packNext = 0;
        _f.found = false;
        _f.foundBy.Clear();
        _f.strikeAt = kNever;
        _f.lockAt = kNever;
        _f.locked = false;
        _f.nextPose = kNever;
        for (MechanicHandle h : _f.screens)
            Mechanic::Cancel(me, h);
        _f.screens.clear();
        if (_f.suspended)
            return;

        bool const heroic = RaidBossAI::Heroic();
        PickMarks();
        uint32 const n = _hm && _hm->OwnsPack(*this) ? 0 : PackCount(Clamped(), heroic, cycle);
        for (uint32 i = 0; i < n; ++i)
            _f.packTimes.push_back(startMs + PackSpawnMs(i, n));
        LogCycle("cycle", Acore::StringFormat("n={} marks={} pack={} screen={}", cycle, _f.marks.size(), n,
            ScreenSlots(Clamped(), uint32(_f.marks.size()))));
        if (_hm)
            _hm->OnCycleStart(*this, cycle);
    }

    // AR1: 1 per 20, never her tank; the other tank only when too few others stand (STAGE-D5 designer question 6).
    void PickMarks()
    {
        ClearMarks("repick");
        // Her tank: her victim, else (out of a hunt, before she has turned on anyone) the top of her threat list.
        Unit const* tank = me->GetVictim();
        if (!tank)
            tank = SelectTarget(SelectTargetMethod::MaxThreat, 0);
        std::vector<Player*> pool;
        std::vector<Player*> nonTanks;
        for (Player* p : FightPlayers())
        {
            if (p == tank)
                continue;
            pool.push_back(p);
            if (!p->HasTankSpec())
                nonTanks.push_back(p);
        }
        uint32 const n = MarkCount(Clamped());
        std::vector<Player*> from = nonTanks.size() >= n ? nonTanks : pool;
        for (std::size_t i = from.size(); i > 1; --i)
            std::swap(from[i - 1], from[urand(0, uint32(i - 1))]);
        if (from.size() > n)
            from.resize(n);
        for (Player* p : from)
        {
            me->AddAura(SPELL_MARK, p);
            _f.marks.push_back(p->GetGUID());
            _f.markLast.push_back(p->GetPosition());
            Talk(TEXT_MARK, p);
        }
        Screen();
        LogCycle("mark", Acore::StringFormat("n={} of={} pool={}", _f.marks.size(), n, pool.size()));
    }

    // AR6: the bots' screen ring round each Mark (BM-Z2 Screen): damage dealers, never a Mark.
    void Screen()
    {
        for (MechanicHandle h : _f.screens)
            Mechanic::Cancel(me, h);
        _f.screens.clear();
        uint32 const slots = ScreenSlots(Clamped(), uint32(_f.marks.size()));
        bool const through = _hm && _hm->ScreenThroughHunt(*this);
        uint32 const now = FightMs();
        uint32 const end = _f.cycleStart + (through ? Tune::kCycleMs : Tune::kHuntAtMs);
        if (end <= now)
            return;
        BossMechanics::Eligibility dealers = NotMarked();
        dealers.roles = BossMechanics::Role::Damage;
        for (ObjectGuid const& guid : _f.marks)
        {
            Player* mark = ObjectAccessor::GetPlayer(*me, guid);
            if (!mark)
                continue;
            MechanicRef ref = Mechanic::Screen(me, mark, BossMechanics::Screens::Spec().Radius(Tune::kScreenRadiusYd)
                .Slots(uint8(slots)), Ms(end - now));
            if (!ref.IsValid())
                continue;
            ref.Eligible(dealers).Within(Plaza()).Tag(TAG_SCREEN);
            _f.screens.push_back(ref.Handle());
        }
    }

    // Each Mark's last known spot (alive and on the map), every beat and before every strike.
    void NoteMarks()
    {
        _f.markLast.resize(_f.marks.size());
        for (std::size_t i = 0; i < _f.marks.size(); ++i)
            if (Player* p = ObjectAccessor::GetPlayer(*me, _f.marks[i]))
                if (p->IsAlive() && p->IsInMap(me))
                    _f.markLast[i] = p->GetPosition();
    }

    Player* MarkUnit(std::size_t i) const
    {
        if (i >= _f.marks.size())
            return nullptr;
        Player* p = ObjectAccessor::GetPlayer(*me, _f.marks[i]);
        return p && p->IsAlive() && p->IsInMap(me) ? p : nullptr;
    }

    std::vector<Spot> MarkSpots()
    {
        NoteMarks();
        std::vector<Spot> out;
        for (Position const& p : _f.markLast)
            out.push_back(SpotOf(p));
        return out;
    }

    bool IsMark(Unit const* u) const
    {
        return u && std::find(_f.marks.begin(), _f.marks.end(), u->GetGUID()) != _f.marks.end();
    }

    // ---- the troll window -------------------------------------------------------------------------------------------

    void UpdateTroll(uint32 now)
    {
        UpdateLeaps(now);
        if (_f.suspended)
            return;
        uint32 const in = now > _f.cycleStart ? now - _f.cycleStart : 0;
        if (now >= _f.painAt && in < Tune::kHuntAtMs)
        {
            if (Unit* tank = me->GetVictim())
                me->CastSpell(tank, kStockShadowWordPain, true);
            _f.painAt += Tune::kPainEveryMs;
        }
        if (!_f.gouged && in >= Tune::kGougeAtMs)
            Gouge();
        std::vector<uint32> const leaps = LeapTimes(RaidBossAI::Heroic());
        if (_f.leapsStarted < leaps.size() && in >= leaps[_f.leapsStarted])
            StartLeap(_f.leapsStarted, now);
        while (_f.packNext < _f.packTimes.size() && now >= _f.packTimes[_f.packNext])
        {
            ++_f.packNext;
            SpawnProwler("cycle");
        }
        if (in >= Tune::kHuntAtMs && !me->HasUnitState(UNIT_STATE_JUMPING))
            Vanish(now, false);
    }

    // AR7: Gouge and Exposed on her tank; the other tank takes her (the bots' event swap).
    void Gouge()
    {
        _f.gouged = true;
        Unit* tank = me->GetVictim();
        if (!tank)
            return;
        me->CastSpell(tank, SPELL_GOUGE, true);
        me->CastSpell(tank, SPELL_EXPOSED, true);
        bool const swap = Mechanic::TauntSwapNow(me);
        ++_f.gouges;
        LogCycle("gouge", Acore::StringFormat("tank={} n={} swap_event={}", tank->GetName(), _f.gouges, swap ? 1 : 0));
    }

    // AR11 (H): the warning circle on the Mark (it follows them), her jump 0.5 s before it lands.
    bool StartLeap(uint32 index, uint32 now)
    {
        ++_f.leapsStarted;
        Player* mark = MarkUnit(index % std::max<std::size_t>(1, _f.marks.size()));
        if (!mark)
        {
            Log("leap", "skipped mark=none");
            return false;
        }
        Leap leap;
        leap.target = mark->GetGUID();
        leap.landAt = now + Tune::kLeapWarnMs;
        leap.jumpAt = leap.landAt - Tune::kLeapFlightMs;
        MechanicRef ref = Mechanic::Circle(me, mark, Tune::kLeapRadiusYd, Ms(Tune::kLeapWarnMs));
        if (ref.IsValid())
        {
            ref.AnchorOn(mark).Damage(Tune::kLeapPct).TankDamage(Tune::kLeapPct).School(kSchoolPhysical)
                .Spell(SPELL_LEAP_HIT).Rider(SPELL_LEAP_BLEED).Eligible(NotMarked()).Within(Plaza())
                .ZTolerance(Tune::kStrikeZToleranceYd).Tag(TAG_LEAP);
            leap.circle = ref.Handle();
        }
        _f.leaps.push_back(leap);
        ++_f.leapCount;
        LogCycle("leap", Acore::StringFormat("mark={} n={}", mark->GetName(), _f.leapCount));
        return true;
    }

    void UpdateLeaps(uint32 now)
    {
        for (auto it = _f.leaps.begin(); it != _f.leaps.end();)
        {
            if (!it->jumped && now >= it->jumpAt)
            {
                it->jumped = true;
                if (Unit* target = ObjectAccessor::GetUnit(*me, it->target))
                    if (target->IsAlive() && InPlaza(target->GetPositionX(), target->GetPositionY()))
                    {
                        DoCastSelf(SPELL_LEAP_LOOK, true);
                        JumpTo(SpotOf(target->GetPosition()), Tune::kLeapFlightMs);
                    }
            }
            if (now >= it->landAt)
            {
                it = _f.leaps.erase(it);    // the registry resolved the landing
                continue;
            }
            ++it;
        }
    }

    // ---- the hunt ---------------------------------------------------------------------------------------------------

    // AR2: the panther vanishes; she (and the clones, H) hide; the bots' sweep starts; the strike in 15 s.
    bool Vanish(uint32 now, bool test)
    {
        for (Leap const& l : _f.leaps)
            if (l.circle)
                Mechanic::Cancel(me, l.circle);
        _f.leaps.clear();
        if (!(_hm && _hm->ScreenThroughHunt(*this)))
        {
            for (MechanicHandle h : _f.screens)
                Mechanic::Cancel(me, h);
            _f.screens.clear();
        }
        bool const heroic = RaidBossAI::Heroic();
        _f.phase = Phase::Hunt;
        ++_f.hunts;
        _f.strike = _f.forcedStrike ? *_f.forcedStrike : Strike(urand(0, kStrikeCount - 1));
        _f.forcedStrike.reset();
        _f.found = false;
        _f.foundBy.Clear();
        _f.strikeAt = test ? now + Tune::kHuntMs : _f.cycleStart + Tune::kCycleMs;
        _f.lockAt = _f.strikeAt - Tune::kLockBeforeStrikeMs;
        _f.locked = false;
        _f.nextFindCheck = now;
        _f.nextPose = kNever;
        _f.lockPoints.assign(_f.marks.size(), Spot{});
        _f.pounceLength.assign(_f.marks.size(), 0.f);

        Talk(TEXT_VANISH);
        DoCastSelf(SPELL_VANISH_LOOK, true);
        me->AttackStop();
        me->SetReactState(REACT_PASSIVE);
        me->GetMotionMaster()->Clear(false);
        me->GetMotionMaster()->MoveIdle();
        me->StopMoving();
        // AR8: a gong rung just before the vanish still shows everything unseen until it lapses (UpdateReveal hides
        // her then); she takes damage while shown, so she is shown too (R-PRI-B m2).
        bool const revealing = _f.revealUntil && now < _f.revealUntil;
        me->SetVisible(revealing);
        if (revealing)
            DoCastSelf(SPELL_GONG_REVEAL, true);
        DoCastSelf(SPELL_PANTHER_FORM, true);
        SetDaggers(false);

        std::vector<Spot> const marks = MarkSpots();
        std::vector<Spot> players;
        for (Player* p : FightPlayers())
            players.push_back(SpotOf(p->GetPosition()));
        auto rand = [](uint32 n) { return n ? urand(0, n - 1) : 0u; };
        auto onFloor = [this](float x, float y) { return OnFloor(x, y); };
        std::vector<Spot> taken;
        std::optional<Spot> const spot = PickHideSpot(marks, taken, players, rand, onFloor);
        Spot const at = spot ? *spot : SpotOf(me->GetPosition());
        float const facing = marks.empty() ? me->GetOrientation()
            : std::atan2(marks.front().y - at.y, marks.front().x - at.x);
        _f.hide = Position(at.x, at.y, FloorZ(at.x, at.y), facing);
        me->NearTeleportTo(_f.hide.GetPositionX(), _f.hide.GetPositionY(), _f.hide.GetPositionZ(), facing);
        taken.push_back(at);

        // AR10 (H): the clones hide with her, each with a Mark of its own.
        if (heroic)
        {
            Talk(TEXT_CLONES);
            uint32 const n = CloneCount(Clamped());
            for (uint32 i = 0; i < n; ++i)
            {
                std::optional<Spot> const c = PickHideSpot(marks, taken, players, rand, onFloor);
                if (!c)
                    continue;
                taken.push_back(*c);
                Position const pos(c->x, c->y, FloorZ(c->x, c->y), facing);
                Creature* clone = me->SummonCreature(NPC_CLONE, pos, TEMPSUMMON_MANUAL_DESPAWN);
                if (!clone)
                    continue;
                clone->SetVisible(revealing);
                clone->CastSpell(clone, SPELL_CLONE_LOOK, true);
                if (revealing)
                    clone->CastSpell(clone, SPELL_GONG_REVEAL, true);
                Clone entry;
                entry.guid = clone->GetGUID();
                entry.at = *c;
                entry.mark = marks.empty() ? 0 : i % marks.size();
                _f.clones.push_back(entry);
            }
        }

        StartSearch();
        LogCycle("vanish", Acore::StringFormat("n={} strike={} at=({:.1f}, {:.1f}) mark_yd={:.1f} clones={} "
            "points={}{}", _f.hunts, StrikeName(_f.strike), at.x, at.y, NearestYd(at, marks), _f.clones.size(),
            SearchPoints().size(), test ? " test=1" : ""));
        if (_hm)
            _hm->OnVanish(*this);
        return true;
    }

    // Section 7 #8 A: the honest sweep (BM-Z2 Search): fixed points over where she can hide, the bots split them;
    // the Mark does not search (nor the screen on a hard mode pull).
    void StartSearch()
    {
        BossMechanics::Searches::Spec spec;
        for (Spot const& s : SearchPoints())
            spec.Point(BossMechanics::Geo::Vec3{ s.x, s.y, FloorZ(s.x, s.y) });
        spec.HideUnit(me->GetGUID().GetRawValue());
        for (Clone const& c : _f.clones)
            spec.HideUnit(c.guid.GetRawValue());
        spec.FindYd(Tune::kFindYd).ZTolerance(Tune::kFindZToleranceYd);
        if (_hm && _hm->ScreenThroughHunt(*this))
            spec.ExceptScreens();
        std::weak_ptr<HitQueue> queue = _queue;
        uint32 const serial = _serial;
        spec.OnFound([queue, serial](uint64 hidden, uint32 /*index*/, uint64 finder)
        {
            if (std::shared_ptr<HitQueue> q = queue.lock())
                if (q->fight == serial)
                    q->finds.emplace_back(hidden, finder);
        });
        uint32 const now = FightMs();
        uint32 const window = _f.strikeAt > now ? _f.strikeAt - now : 0;
        MechanicRef ref = Mechanic::Search(me, spec, Ms(window));
        if (ref.IsValid())
        {
            ref.Eligible(NotMarked()).Within(Plaza()).Tag(TAG_HUNT);
            _f.search = ref.Handle();
        }
    }

    void UpdateHunt(uint32 now)
    {
        if (_f.suspended)
            return;
        if (now >= _f.nextFindCheck)
        {
            _f.nextFindCheck = now + Tune::kFindCheckMs;
            CheckFinds(now);
        }
        if (_f.found && now >= _f.nextPose)
        {
            DoCastSelf(PoseSpell(_f.strike), true);
            _f.nextPose = now + Tune::kPoseEveryMs;
        }
        if (!_f.locked && now >= _f.lockAt)
            LockLanes();
        if (now >= _f.strikeAt)
            StrikeNow(now);
    }

    // AR2 / AR10: anyone within 8 yd finds her (or a clone): the spec's proximity check, beside the bots' sweep.
    void CheckFinds(uint32 now)
    {
        std::vector<Player*> const players = FightPlayers();
        if (!_f.found)
            if (Player* by = WithinFind(me, players))
                HerFound(by, now);
        for (Clone& c : _f.clones)
            if (!c.found)
                if (Creature* clone = me->GetMap()->GetCreature(c.guid))
                    if (Player* by = WithinFind(clone, players))
                        CloneFound(c, by, now);
    }

    Player* WithinFind(WorldObject const* hidden, std::vector<Player*> const& players) const
    {
        for (Player* p : players)
            if (hidden->GetExactDist2d(p) <= Tune::kFindYd
                && std::fabs(hidden->GetPositionZ() - p->GetPositionZ()) <= Tune::kFindZToleranceYd)
                return p;
        return nullptr;
    }

    void DrainQueue(uint32 now)
    {
        if (_queue->finds.empty())
            return;
        std::vector<std::pair<uint64, uint64>> finds;
        finds.swap(_queue->finds);
        if (_f.phase != Phase::Hunt)
            return;
        for (auto const& [hidden, finder] : finds)
        {
            Player* by = ObjectAccessor::GetPlayer(*me, ObjectGuid(finder));
            if (hidden == me->GetGUID().GetRawValue())
            {
                if (!_f.found)
                    HerFound(by, now);
                continue;
            }
            for (Clone& c : _f.clones)
                if (!c.found && c.guid.GetRawValue() == hidden)
                    CloneFound(c, by, now);
        }
    }

    // AR2: found: the raid sees her, her pose, the emote and the strike's shapes; she can be hit. The sweep stops on
    // normal (BM-Z2 designer question 1's default: the bots go to the strike); on heroic it runs on until every clone
    // is found or the lanes lock (SweepDone: an unseen clone lane crosses the Ravage stack, R-PRI-B M2).
    void HerFound(Player* by, uint32 now)
    {
        _f.found = true;
        _f.foundBy = by ? by->GetGUID() : ObjectGuid::Empty;
        _f.foundAt = now;
        ++_f.finds;
        me->SetVisible(true);
        DoCastSelf(SPELL_FOUND_LOOK, true);
        DoCastSelf(PoseSpell(_f.strike), true);
        _f.nextPose = now + Tune::kPoseEveryMs;
        Talk(FoundText(_f.strike));
        StopSweepIfDone();
        RegisterStrikeShapes(now);
        uint32 const into = now + Tune::kHuntMs > _f.strikeAt ? now + Tune::kHuntMs - _f.strikeAt : 0;
        LogCycle("found", Acore::StringFormat("by={} in={:.1f}s strike={} left={:.1f}s", by ? by->GetName()
            : std::string("test"), into / 1000.f, StrikeName(_f.strike),
            (_f.strikeAt > now ? _f.strikeAt - now : 0) / 1000.f));
    }

    void CloneFound(Clone& c, Player* by, uint32 now)
    {
        c.found = true;
        ++_f.clonesFound;
        Creature* clone = me->GetMap()->GetCreature(c.guid);
        if (clone)
        {
            clone->SetVisible(true);
            clone->CastSpell(clone, SPELL_FOUND_LOOK, true);
        }
        c.lane = RegisterLane(Spot(c.at), c.mark, Tune::kShadowPounceLengthYd, Tune::kShadowPounceWidthYd,
            c.locked ? std::optional<Spot>(c.lockPoint) : std::nullopt, TAG_SHADOW_POUNCE, now);
        LogCycle("clone", Acore::StringFormat("found by={} left={:.1f}s", by ? by->GetName() : std::string("-"),
            (_f.strikeAt > now ? _f.strikeAt - now : 0) / 1000.f));
        StopSweepIfDone();
    }

    uint32 ClonesUnfound() const
    {
        uint32 n = 0;
        for (Clone const& c : _f.clones)
            if (!c.found)
                ++n;
        return n;
    }

    void StopSweepIfDone()
    {
        if (!_f.search || !SweepDone(RaidBossAI::Heroic(), _f.found, ClonesUnfound(), _f.locked))
            return;
        Mechanic::Cancel(me, _f.search);
        _f.search = MechanicHandle{};
    }

    // AR3-AR5: the found strike's shapes on every Mark (telegraph only: the strike's damage is the script's, the same
    // found or not, so the shape the raid sees is the one that lands).
    void RegisterStrikeShapes(uint32 now)
    {
        uint32 const warn = _f.strikeAt > now ? _f.strikeAt - now : 0;
        for (std::size_t i = 0; i < _f.marks.size(); ++i)
        {
            Player* mark = MarkUnit(i);
            if (!mark && !(_f.strike == Strike::Pounce && _f.locked))
                continue;
            switch (_f.strike)
            {
                case Strike::Ravage:
                {
                    // Stand with the Mark: everyone in (the Mark carries it).
                    MechanicRef ref = Mechanic::Stack(me, mark, Tune::kRavageRadiusYd, Ms(warn));
                    if (ref.IsValid())
                    {
                        ref.Within(Plaza()).ZTolerance(Tune::kStrikeZToleranceYd).Tag(TAG_RAVAGE);
                        _f.strikeShapes.push_back(ref.Handle());
                    }
                    break;
                }
                case Strike::Scatter:
                {
                    // Leave the Mark: everyone but the Marks out; the Mark's bot walks to an edge away from the raid.
                    BossMechanics::DropSpotRule drop;
                    drop.Room(PlazaOutline()).Edge().Away().Within(Plaza());
                    MechanicRef ref = Mechanic::Circle(me, mark, Tune::kScatterRadiusYd, Ms(warn));
                    if (ref.IsValid())
                    {
                        ref.AnchorOn(mark).Eligible(NotMarked()).DropSpot(drop).Within(Plaza())
                            .ZTolerance(Tune::kStrikeZToleranceYd).Tag(TAG_SCATTER);
                        _f.strikeShapes.push_back(ref.Handle());
                    }
                    break;
                }
                case Strike::Pounce:
                {
                    float length = _f.pounceLength[i];
                    if (!_f.locked)
                        length = PounceLane(SpotOf(_f.hide), SpotOf(mark->GetPosition())).length;
                    _f.pounceLength[i] = length;
                    MechanicHandle const h = RegisterLane(SpotOf(_f.hide), i, length, Tune::kPounceWidthYd,
                        _f.locked ? std::optional<Spot>(_f.lockPoints[i]) : std::nullopt, TAG_POUNCE, now);
                    if (h)
                        _f.strikeShapes.push_back(h);
                    break;
                }
            }
        }
    }

    // A lane from `from` through Mark `markIndex` (H and the Pounce): carried on the Mark until the lock (the Mark's
    // bot turns it off the raid: BM-Z2 AimOff), or fixed toward `lockPoint` once locked. Every Mark is immune.
    MechanicHandle RegisterLane(Spot from, std::size_t markIndex, float length, float width,
        std::optional<Spot> lockPoint, uint32 tag, uint32 now)
    {
        uint32 const warn = _f.strikeAt > now ? _f.strikeAt - now : 0;
        Position const start(from.x, from.y, FloorZ(from.x, from.y));
        if (lockPoint)
        {
            float const facing = std::atan2(lockPoint->y - from.y, lockPoint->x - from.x);
            MechanicRef ref = Mechanic::Line(me, BossMechanics::Anchor(start), facing, length, width, Ms(warn));
            if (!ref.IsValid())
                return MechanicHandle{};
            ref.Eligible(NotMarked()).Within(Plaza()).ZTolerance(Tune::kStrikeZToleranceYd).Tag(tag);
            return ref.Handle();
        }
        Player* mark = MarkUnit(markIndex);
        if (!mark)
            return MechanicHandle{};
        BossMechanics::ZoneSpec spec{ BossMechanics::Anchor(start), BossMechanics::Shape::Line(length, width),
            BossMechanics::Anchor(mark) };
        BossMechanics::DropSpotRule drop;
        drop.AimOff().Within(Plaza());
        MechanicRef ref = Mechanic::Zone(me, spec, Ms(warn));
        if (!ref.IsValid())
            return MechanicHandle{};
        ref.Eligible(NotMarked()).DropSpot(drop).Within(Plaza()).ZTolerance(Tune::kStrikeZToleranceYd).Tag(tag);
        return ref.Handle();
    }

    // AR5 / AR10: 2 s before the strike every lane stops following its Mark (BM-Z2 LockAim); the lock point is kept
    // for the strike, found or not.
    void LockLanes()
    {
        _f.locked = true;
        StopSweepIfDone();      // the heroic sweep for the clones ends at the lock: the bots take their strike spots
        NoteMarks();
        for (std::size_t i = 0; i < _f.marks.size(); ++i)
        {
            _f.lockPoints[i] = SpotOf(_f.markLast[i]);
            if (_f.strike == Strike::Pounce && _f.pounceLength[i] <= 0.f)
                _f.pounceLength[i] = PounceLane(SpotOf(_f.hide), _f.lockPoints[i]).length;
        }
        if (_f.strike == Strike::Pounce)
            for (MechanicHandle h : _f.strikeShapes)
                Mechanic::LockAim(me, h);
        for (Clone& c : _f.clones)
        {
            c.locked = true;
            c.lockPoint = c.mark < _f.markLast.size() ? SpotOf(_f.markLast[c.mark]) : c.at;
            if (c.lane)
                Mechanic::LockAim(me, c.lane);
        }
        Log("lock", Acore::StringFormat("strike={} clones={}", StrikeName(_f.strike), _f.clones.size()));
    }

    // The strike, 15 s after the vanish, found or not: the damage on every Mark, the clones' lanes, then she leaps out
    // and the next cycle starts.
    void StrikeNow(uint32 now)
    {
        if (!_f.locked)
            LockLanes();
        bool const heroic = RaidBossAI::Heroic();
        std::vector<Player*> const players = FightPlayers();
        uint32 const marks = uint32(_f.marks.size());
        uint32 hit = 0;
        uint32 markHits = 0;
        Spot land = SpotOf(_f.hide);
        std::size_t const n = std::min({ _f.marks.size(), _f.markLast.size(), _f.lockPoints.size(),
            _f.pounceLength.size() });
        for (std::size_t i = 0; i < n; ++i)
        {
            Player* mark = MarkUnit(i);
            Spot const at = _f.strike == Strike::Pounce ? _f.lockPoints[i] : SpotOf(_f.markLast[i]);
            float const markZ = _f.markLast[i].GetPositionZ();
            auto level = [markZ](Player* p)
            {
                return std::fabs(p->GetPositionZ() - markZ) <= Tune::kStrikeZToleranceYd;
            };
            switch (_f.strike)
            {
                case Strike::Ravage:
                {
                    std::vector<Player*> inside;
                    for (Player* p : players)
                        if (level(p) && InCircle(at, Tune::kRavageRadiusYd, p->GetPositionX(), p->GetPositionY()))
                            inside.push_back(p);
                    float const share = RavageSharePct(Clamped(), marks, uint32(inside.size()));
                    for (Player* p : inside)
                    {
                        int32 const bp = int32(std::min<uint32>(DungeonKit::RefFlatOn(me, p, share),
                            uint32(std::numeric_limits<int32>::max())));
                        me->CastCustomSpell(p, SPELL_RAVAGE_HIT, &bp, nullptr, nullptr, true);
                        ++hit;
                    }
                    Log("ravage", Acore::StringFormat("mark={} inside={} share={:.1f}%", i, inside.size(), share));
                    if (i == 0)
                        land = at;
                    break;
                }
                case Strike::Scatter:
                {
                    for (Player* p : players)
                        if (!IsMark(p) && level(p)
                            && InCircle(at, Tune::kScatterRadiusYd, p->GetPositionX(), p->GetPositionY()))
                        {
                            me->CastSpell(p, SPELL_SCATTER_HIT, true);
                            ++hit;
                        }
                    if (mark)
                    {
                        me->CastSpell(mark, SPELL_STRIKE_MARK_HIT, true);
                        ++markHits;
                    }
                    if (i == 0)
                        land = at;
                    break;
                }
                case Strike::Pounce:
                {
                    Lane const lane{ SpotOf(_f.hide), at, _f.pounceLength[i], Tune::kPounceWidthYd };
                    for (Player* p : players)
                        if (!IsMark(p) && level(p) && InLane(lane, p->GetPositionX(), p->GetPositionY()))
                        {
                            me->CastSpell(p, SPELL_POUNCE_HIT, true);
                            ++hit;
                        }
                    if (mark)
                    {
                        me->CastSpell(mark, SPELL_STRIKE_MARK_HIT, true);
                        ++markHits;
                    }
                    if (i == 0)
                        land = PounceLanding(lane);
                    break;
                }
            }
        }
        // AR10 (H): every clone's Shadow Pounce, found or not.
        uint32 cloneHits = 0;
        for (Clone const& c : _f.clones)
        {
            Lane const lane = ShadowPounceLane(c.at, c.lockPoint);
            for (Player* p : players)
                if (!IsMark(p) && InLane(lane, p->GetPositionX(), p->GetPositionY()))
                {
                    me->CastSpell(p, SPELL_SHADOW_POUNCE_HIT, true);
                    ++cloneHits;
                }
        }
        if (!_f.found)
        {
            Talk(TEXT_STRIKE_DARK);
            ++_f.unfound;
        }
        ++_f.strikes[uint8(_f.strike)];
        Strike const strike = _f.strike;
        bool const found = _f.found;
        LogCycle("strike", Acore::StringFormat("type={} found={} marks={} hit={} mark_hits={} clone_lanes={} "
            "clone_hits={} heroic={}", StrikeName(strike), found ? 1 : 0, marks, hit, markHits, _f.clones.size(),
            cloneHits, heroic ? 1 : 0));

        CancelHuntShapes();
        DespawnClones();
        BackToTroll(&land);
        if (_hm)
            _hm->OnStrike(*this, strike, found);
        uint32 const start = _f.strikeAt;
        StartCycle(_f.cycle + 1, start <= now ? start : now);
    }

    // She shows herself, leaps to `land` (the strike's spot) and is the troll again.
    void BackToTroll(Spot const* land)
    {
        me->SetVisible(true);
        me->RemoveAurasDueToSpell(SPELL_PANTHER_FORM);
        SetDaggers(true);
        if (land)
        {
            DoCastSelf(SPELL_LEAP_LOOK, true);
            JumpTo(*land, 0);
        }
        me->SetReactState(REACT_AGGRESSIVE);
    }

    void CancelHuntShapes()
    {
        if (_f.search)
            Mechanic::Cancel(me, _f.search);
        _f.search = MechanicHandle{};
        for (MechanicHandle h : _f.strikeShapes)
            Mechanic::Cancel(me, h);
        _f.strikeShapes.clear();
        for (Clone const& c : _f.clones)
            if (c.lane)
                Mechanic::Cancel(me, c.lane);
    }

    void DespawnClones()
    {
        for (Clone const& c : _f.clones)
            if (Creature* clone = me->GetMap()->GetCreature(c.guid))
                clone->DespawnOrUnsummon();
        _f.clones.clear();
    }

    // ---- the gongs and the reveal -----------------------------------------------------------------------------------

    void FindGongs()
    {
        _f.gongs.clear();
        for (uint32 entry : { kGongStockEntry, kGongFloorEntry })
            if (GameObject* go = me->FindNearestGameObject(entry, 150.f))
            {
                Gong g;
                g.guid = go->GetGUID();
                g.entry = entry;
                _f.gongs.push_back(g);
                go->RemoveGameObjectFlag(GO_FLAG_NOT_SELECTABLE);
            }
    }

    Gong* GongOf(GameObject* go)
    {
        for (Gong& g : _f.gongs)
            if (g.guid == go->GetGUID())
                return &g;
        if (go->GetEntry() != kGongStockEntry && go->GetEntry() != kGongFloorEntry)
            return nullptr;
        Gong g;
        g.guid = go->GetGUID();
        g.entry = go->GetEntry();
        _f.gongs.push_back(g);
        return &_f.gongs.back();
    }

    // Each beat: a spent gong becomes clickable again once its 2 min are up; a bot 3 s within reach rings a ready one
    // (ruling 100; not relied on: nothing steers a bot to a gong).
    void UpdateGongs(uint32 now)
    {
        std::vector<Player*> const players = FightPlayers();
        for (Gong& g : _f.gongs)
        {
            GameObject* go = me->GetMap()->GetGameObject(g.guid);
            if (!go)
                continue;
            if (!GongReady(g.lastRing, now))
                continue;
            if (go->HasGameObjectFlag(GO_FLAG_NOT_SELECTABLE))
                go->RemoveGameObjectFlag(GO_FLAG_NOT_SELECTABLE);
            Player* ringer = nullptr;
            std::map<ObjectGuid, uint32> dwell;
            for (Player* p : players)
            {
                if (!ZulGurubKit::IsBotPlayer(p) || p->GetExactDist(go) > Tune::kGongReachYd)
                    continue;
                auto it = g.dwell.find(p->GetGUID());
                uint32 const ms = (it != g.dwell.end() ? it->second : 0) + kBeatMs;
                dwell[p->GetGUID()] = ms;
                if (ms > Tune::kGongBotDwellMs && !ringer)
                    ringer = p;
            }
            g.dwell.swap(dwell);
            if (ringer)
                RingGong(go, ringer, true);
        }
    }

    // AR8: for 5 s everything unseen in the room is seen: her (in a hunt, not found), the clones, the hidden prowlers.
    void Reveal(uint32 now)
    {
        _f.revealUntil = now + Tune::kGongRevealMs;
        if (_f.phase == Phase::Hunt && !_f.found)
        {
            me->SetVisible(true);
            DoCastSelf(SPELL_GONG_REVEAL, true);
        }
        for (Clone const& c : _f.clones)
            if (!c.found)
                if (Creature* clone = me->GetMap()->GetCreature(c.guid))
                {
                    clone->SetVisible(true);
                    clone->CastSpell(clone, SPELL_GONG_REVEAL, true);
                }
        for (auto const& [guid, mark] : _f.prowlerMark)
            if (!_seen.IsShown(guid))
                if (Creature* prowler = me->GetMap()->GetCreature(guid))
                {
                    _seen.Force(prowler, true);
                    prowler->CastSpell(prowler, SPELL_GONG_REVEAL, true);
                    _f.revealed.push_back(guid);
                }
    }

    void UpdateReveal(uint32 now)
    {
        if (!_f.revealUntil || now < _f.revealUntil)
            return;
        _f.revealUntil = 0;
        if (_f.phase == Phase::Hunt && !_f.found)
            me->SetVisible(false);
        for (Clone const& c : _f.clones)
            if (!c.found)
                if (Creature* clone = me->GetMap()->GetCreature(c.guid))
                    clone->SetVisible(false);
        std::vector<Player*> const players = FightPlayers();
        for (ObjectGuid const& guid : _f.revealed)
        {
            Creature* prowler = me->GetMap()->GetCreature(guid);
            if (!prowler || !prowler->IsAlive() || !_f.prowlerMark.count(guid))
                continue;
            // A prowler a player stands within 3 yd of stays seen (the latch).
            bool near = false;
            for (Player* p : players)
                if (prowler->GetExactDist(p) <= Tune::kProwlerSeenYd)
                    near = true;
            if (!near)
                _seen.Force(prowler, false);
        }
        _f.revealed.clear();
    }

    // ---- bursts, the enrage, helpers --------------------------------------------------------------------------------

    // AR12 (H): the dead prowler's spot swells for 2 s, then bursts 6 yd round it.
    void StartBurst(Position const& at)
    {
        float const pct = _hm ? _hm->BurstPct(*this) : Tune::kBurstPct;
        Burst burst;
        if (Creature* stalker = me->SummonCreature(NPC_BURST, at, TEMPSUMMON_TIMED_DESPAWN, Tune::kBurstDelayMs + 2000))
        {
            stalker->CastSpell(stalker, SPELL_BURST_SWELL, true);
            burst.stalker = stalker->GetGUID();
        }
        burst.burstAt = FightMs() + Tune::kBurstDelayMs;
        MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(at), Tune::kBurstRadiusYd,
            Ms(Tune::kBurstDelayMs));
        if (ref.IsValid())
            ref.Damage(pct).TankDamage(pct).School(kSchoolShadow).Spell(SPELL_BURST_HIT).Within(Plaza())
                .ZTolerance(Tune::kStrikeZToleranceYd).Tag(TAG_BURST);
        _f.bursts.push_back(burst);
        ++_f.burstCount;
        LogCycle("burst", Acore::StringFormat("n={} pct={:.0f}", _f.burstCount, pct));
    }

    void UpdateBursts(uint32 now)
    {
        for (auto it = _f.bursts.begin(); it != _f.bursts.end();)
        {
            if (now < it->burstAt)
            {
                ++it;
                continue;
            }
            if (Creature* stalker = me->GetMap()->GetCreature(it->stalker))
                stalker->CastSpell(stalker, SPELL_BURST_LOOK, true);
            it = _f.bursts.erase(it);
        }
    }

    void HardEnrage()
    {
        _f.enraged = true;
        me->CastSpell(me, SPELL_HARD_ENRAGE, true);
        Talk(TEXT_HARD_ENRAGE);
        LogCycle("enrage", Acore::StringFormat("at={}s", FightMs() / 1000));
    }

    // Stock boss_arlokk: the daggers in both hands as the troll, none as the panther.
    void SetDaggers(bool on)
    {
        me->SetUInt32Value(UNIT_VIRTUAL_ITEM_SLOT_ID + 0, on ? kStockDagger : 0);
        me->SetUInt32Value(UNIT_VIRTUAL_ITEM_SLOT_ID + 1, on ? kStockDagger : 0);
    }

    // Her leap to `to` (on the floor; rule 19), arriving in about `flightMs` (0: at the jump's own speed).
    void JumpTo(Spot const& to, uint32 flightMs)
    {
        float const z = FloorZ(to.x, to.y);
        float const dist = me->GetExactDist2d(to.x, to.y);
        if (dist < 1.f)
            return;
        float speedXY = Tune::kJumpSpeedXY;
        if (flightMs)
            speedXY = std::max(speedXY, dist * 1000.f / float(flightMs));
        me->GetMotionMaster()->MoveJump(to.x, to.y, z, speedXY, Tune::kJumpSpeedZ);
    }

    // The plaza's floor at (x, y): the map height near kFloorZ, else kFloorZ itself (the floor is flat, 41.4-41.5).
    float FloorZ(float x, float y) const
    {
        float const z = me->GetMapHeight(x, y, kFloorZ + 2.f);
        return z > INVALID_HEIGHT && std::fabs(z - kFloorZ) <= kFloorDz ? z : kFloorZ;
    }

    bool OnFloor(float x, float y) const
    {
        if (!InPlaza(x, y))
            return false;
        float const z = me->GetMapHeight(x, y, kFloorZ + 2.f);
        return z > INVALID_HEIGHT && std::fabs(z - kFloorZ) <= kFloorDz;
    }

    static Player* Nearest(WorldObject const* from, std::vector<Player*> const& players)
    {
        Player* best = nullptr;
        for (Player* p : players)
            if (!best || from->GetExactDist(p) < from->GetExactDist(best))
                best = p;
        return best;
    }

    static float NearestYd(Spot const& at, std::vector<Spot> const& set)
    {
        float best = 1e9f;
        for (Spot const& s : set)
            best = std::min(best, Dist2d(at.x, at.y, s.x, s.y));
        return set.empty() ? 0.f : best;
    }

    uint32 SeenProwlers() const
    {
        uint32 n = 0;
        for (auto const& [guid, mark] : _f.prowlerMark)
            if (_seen.IsShown(guid))
                ++n;
        return n;
    }

    FightState _f;
    std::unique_ptr<ArlokkHardMode> _hm;
    std::shared_ptr<HitQueue> _queue;
    uint32 _serial = 0;
    DungeonKit::ArenaGuard _arena;
    DungeonKit::SeenNear _seen;
};

// ---- the prowlers (npc_zg_arlokk_prowler) ---------------------------------------------------------------------------

// AR6: no threat list (passive: never turns on whoever hits it); it walks to its Mark (the boss names it), Ambushes it
// unseen, bites it seen. Slows, roots and stuns hold it. In combat with the raid from its summon (the frame zones it
// in), so it never evades while she fights.
struct npc_zg_arlokk_prowler : public ScriptedAI
{
    explicit npc_zg_arlokk_prowler(Creature* creature) : ScriptedAI(creature) { }

    void Reset() override
    {
        me->SetReactState(REACT_PASSIVE);
        me->SetWalk(true);
        _retargetMs = 0;
        _biteMs = Tune::kBiteEveryMs;
        _target.Clear();
    }

    void AttackStart(Unit* /*who*/) override { }
    void MoveInLineOfSight(Unit* /*who*/) override { }

    void EnterEvadeMode(EvadeReason why) override
    {
        if (boss_arlokk_rework::InInstanceOf(me))
            return;     // she still fights: keep hunting
        ScriptedAI::EnterEvadeMode(why);
        me->DespawnOrUnsummon();
    }

    void JustDied(Unit* /*killer*/) override
    {
        if (boss_arlokk_rework* boss = boss_arlokk_rework::InInstanceOf(me))
            boss->ProwlerDied(me);
    }

    void UpdateAI(uint32 diff) override
    {
        boss_arlokk_rework* boss = boss_arlokk_rework::InInstanceOf(me);
        if (!boss)
            return;     // the fight's end despawns it
        if (_retargetMs <= diff)
        {
            _retargetMs = Tune::kProwlerRetargetMs;
            Unit* target = boss->ProwlerTarget(me);
            if (!target)
                _target.Clear();
            else if (target->GetGUID() != _target
                || me->GetMotionMaster()->GetCurrentMovementGeneratorType() != CHASE_MOTION_TYPE)
            {
                _target = target->GetGUID();
                me->GetMotionMaster()->MoveChase(target);
            }
        }
        else
            _retargetMs -= diff;
        if (_biteMs > diff)
            _biteMs -= diff;
        else
            _biteMs = 0;

        Unit* target = _target ? ObjectAccessor::GetUnit(*me, _target) : nullptr;
        if (!target || !target->IsAlive() || me->HasUnitState(UNIT_STATE_STUNNED | UNIT_STATE_CASTING))
            return;
        if (!me->IsWithinMeleeRange(target))
            return;
        if (!boss->ProwlerShown(me))
        {
            boss->ProwlerAmbushed(me, target);      // seen first, so the raid sees what hit the Mark
            me->CastSpell(target, SPELL_AMBUSH, true);
            _biteMs = Tune::kBiteEveryMs;
            return;
        }
        if (!_biteMs)
        {
            me->CastSpell(target, SPELL_BITE, true);
            boss->ProwlerBit();
            _biteMs = Tune::kBiteEveryMs;
        }
    }

private:
    ObjectGuid _target;
    uint32 _retargetMs = 0;
    uint32 _biteMs = 0;
};

// ---- the gongs (go_zg_gong_of_bethekk: the stock Gong of Bethekk 180526 and the floor gong 301425) ----------------

// AR8 and the start. Out of the fight the stock gong summons her at the stock spot (stock go_gong_of_bethekk) once,
// while her slot is neither IN_PROGRESS nor DONE and she is not on the map; the floor gong does nothing then. In the
// fight either gong reveals (each once every 2 min). Bots click nothing: their ring is the boss's 3 s rule.
struct go_zg_gong_of_bethekk : public GameObjectAI
{
    explicit go_zg_gong_of_bethekk(GameObject* go) : GameObjectAI(go) { }

    bool GossipHello(Player* player, bool reportUse) override
    {
        if (reportUse || !player)
            return true;
        if (boss_arlokk_rework* boss = boss_arlokk_rework::InInstanceOf(me))
        {
            if (!boss->RingGong(me, player, false) && !ZulGurubKit::IsBotPlayer(player))
                ChatHandler(player->GetSession()).SendNotification(
                    std::string_view("The gong still hums. It cannot be rung again yet."));
            return true;
        }
        if (me->GetEntry() != kGongStockEntry)
            return true;
        InstanceScript* instance = ZulGurubKit::ZgInstance(me);
        if (!instance)
            return true;
        uint32 const state = ZulGurubKit::SlotState(instance, kSlot);
        Creature* arlokk = ObjectAccessor::GetCreature(*me, instance->GetGuidData(kSlot));
        if (state == DONE || state == IN_PROGRESS || (arlokk && arlokk->IsAlive()))
            return true;
        me->SendCustomAnim(0);
        me->SummonCreature(kEntry, Position(kArlokkSummon.x, kArlokkSummon.y, kArlokkSummon.z, kArlokkSummon.o),
            TEMPSUMMON_MANUAL_DESPAWN);
        DungeonKit::LogMechanic(kLogDungeon, kKey, "summon", Acore::StringFormat("by={} bot={}", player->GetName(),
            ZulGurubKit::IsBotPlayer(player) ? 1 : 0));
        return true;
    }
};

// ---- `.dbtest zg arlokk <subcommand>` -------------------------------------------------------------------------------

namespace
{
    boss_arlokk_rework* FindAI(ChatHandler* handler)
    {
        Creature* boss = ZgTest::FindBoss(handler, kEntry);
        boss_arlokk_rework* ai = boss_arlokk_rework::Of(boss);
        if (boss && !ai)
            handler->SendErrorMessage("arlokk: not on boss_arlokk_rework");
        return ai;
    }

    bool FireMech(ChatHandler* handler, bool (boss_arlokk_rework::*fire)(), char const* what)
    {
        boss_arlokk_rework* ai = FindAI(handler);
        if (!ai)
            return false;
        if (!(ai->*fire)())
        {
            handler->SendErrorMessage("arlokk {}: refused (not fighting, the wrong phase or heroic only)", what);
            return false;
        }
        handler->PSendSysMessage("arlokk {}: fired", what);
        return true;
    }

    bool HandleInfo(ChatHandler* handler)
    {
        return ZgTest::ShowBossInfo(handler, kEntry, kSlot);
    }

    bool HandleState(ChatHandler* handler)
    {
        boss_arlokk_rework* ai = FindAI(handler);
        if (!ai)
            return false;
        ai->PrintState(handler);
        return true;
    }

    bool HandleMark(ChatHandler* handler) { return FireMech(handler, &boss_arlokk_rework::TestMark, "mark"); }
    bool HandleGouge(ChatHandler* handler) { return FireMech(handler, &boss_arlokk_rework::TestGouge, "gouge"); }
    bool HandlePack(ChatHandler* handler) { return FireMech(handler, &boss_arlokk_rework::TestPack, "pack"); }
    bool HandleVanish(ChatHandler* handler) { return FireMech(handler, &boss_arlokk_rework::TestVanish, "vanish"); }
    bool HandleFind(ChatHandler* handler) { return FireMech(handler, &boss_arlokk_rework::TestFind, "find"); }
    bool HandleLeap(ChatHandler* handler) { return FireMech(handler, &boss_arlokk_rework::TestLeap, "leap"); }
    bool HandleEnrage(ChatHandler* handler) { return FireMech(handler, &boss_arlokk_rework::TestEnrage, "enrage"); }
    bool HandleReveal(ChatHandler* handler) { return FireMech(handler, &boss_arlokk_rework::TestReveal, "reveal"); }

    // `strike <ravage|scatter|pounce>`: the next strike (in a hunt not yet found: this one).
    bool HandleStrike(ChatHandler* handler, std::string_view which)
    {
        boss_arlokk_rework* ai = FindAI(handler);
        if (!ai)
            return false;
        std::optional<Strike> s;
        for (uint32 i = 0; i < kStrikeCount; ++i)
            if (which == StrikeName(Strike(i)))
                s = Strike(i);
        if (!s || !ai->TestStrike(*s))
        {
            handler->SendErrorMessage("Usage: .dbtest zg arlokk strike <ravage|scatter|pounce> (in a fight)");
            return false;
        }
        handler->PSendSysMessage("arlokk strike: next {}", StrikeName(*s));
        return true;
    }

    // `gong <stock|floor>`: rings that gong as if clicked (its 2 min cooldown applies).
    bool HandleGong(ChatHandler* handler, std::string_view which)
    {
        boss_arlokk_rework* ai = FindAI(handler);
        if (!ai)
            return false;
        uint32 const entry = which == "floor" ? kGongFloorEntry : which == "stock" ? kGongStockEntry : 0;
        if (!entry || !ai->TestGong(entry))
        {
            handler->SendErrorMessage("arlokk gong: refused (usage: gong <stock|floor>; in a fight; off its cooldown)");
            return false;
        }
        handler->PSendSysMessage("arlokk gong {}: rung", which);
        return true;
    }

    ChatCommandTable const& ArlokkTestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info", HandleInfo, SEC_GAMEMASTER, Console::No },
            { "state", HandleState, SEC_GAMEMASTER, Console::No },
            { "mark", HandleMark, SEC_GAMEMASTER, Console::No },
            { "gouge", HandleGouge, SEC_GAMEMASTER, Console::No },
            { "pack", HandlePack, SEC_GAMEMASTER, Console::No },
            { "vanish", HandleVanish, SEC_GAMEMASTER, Console::No },
            { "find", HandleFind, SEC_GAMEMASTER, Console::No },
            { "strike", HandleStrike, SEC_GAMEMASTER, Console::No },
            { "leap", HandleLeap, SEC_GAMEMASTER, Console::No },
            { "gong", HandleGong, SEC_GAMEMASTER, Console::No },
            { "reveal", HandleReveal, SEC_GAMEMASTER, Console::No },
            { "enrage", HandleEnrage, SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_arlokk_rework()
{
    RegisterDungeonReworkCreatureAI(boss_arlokk_rework, ZulGurubRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_zg_arlokk_prowler, ZulGurubRework::kInstanceScriptName);
    RegisterDungeonReworkGameObjectAI(go_zg_gong_of_bethekk, ZulGurubRework::kInstanceScriptName);
    ZgTest::RegisterBoss(kKey, ArlokkTestCommands());
}
