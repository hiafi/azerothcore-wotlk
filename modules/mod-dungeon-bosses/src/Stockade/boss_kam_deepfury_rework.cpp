/*
 * mod-dungeon-bosses, Stormwind Stockade D4: Kam Deepfury (1666), normal (25) and heroic (60). Build spec:
 * docs/dungeons/stormwind-stockade-rework.md "## Kam Deepfury" (KD1-KD6, Build spec 1108), rulings 22-25 and 49;
 * handoff section 3.5 D4 digest, rules 1-56 and the kick table, sections 3.6, 3.8 (his room), 3.9 row 5, 3.10, s7 #27
 * A, #28 A, #30 A, section 10. Replaces SmartAI 1666 rows 0-2 (Defensive Stance 7164, Shield Slam 8242, Improved
 * Blocking 3419; dropped by the S0 rev): the stance is cast as stock, the Slam is a slice copy, the block became Shield
 * Up. Bound by apps/dbc-tools source/npcs/stormwind_stockade/kam_deepfury.py; numbers in KamLogic.h, health in
 * StockadeRework.h Health; the texts in rev_kam_deepfury_stormwind_stockade.sql.
 *
 *   The room   three Powder Kegs (301524, s7 #27 A) stand at kKamKegs from his spawn on (room dressing, re-made at his
 *              reset), each casting the chain (StockadeRework::SPELL_CHAINED) on its Captured Stockade Guard (trio 2,
 *              summoned bound by the instance; no anchor of the instance's). Three powder trails, one per keg. PT1
 *              (user 2026-12-18): each trail is a rope in the fight, a Chain Anchor (301536) at every trail point
 *              holding the rope's State chain (SPELL_FUSE_ROPE, SV 90958) from the one before it; a segment's rope
 *              goes as the spark burns past it and comes back on a stamp; all of it goes when the keg blows. Under it
 *              each trail is still a persistent 2 yd registry line, no longer drawn (NoTelegraph): no damage, F22: the
 *              bots keep off it.
 *   KD1        Light the Trail: from 12 s, every 25 s (heroic 20 s): the yell and a 1.5 s cast (InterruptFlags 0), then
 *              the match lands on a trail's start and a spark runs it to its keg in 8 s (heroic every lightable trail
 *              at once, 1 s faster each round, 15% to everyone per match). The KegSpark trick
 *              (HostageTrickKegSpark.cpp): a stamp is 15% Fire (heroic 20%, Singed 30 s, 60% if already Singed).
 *   KD2        The keg blast, when a spark arrives: 40% (heroic 60%) and Weakened within 8 yd, 10% (heroic 25%) to
 *              everyone, the guard dies (rule 30); then a 5 yd half circle against the wall burns for the fight, 10%
 *              (heroic 15%) every 2 s, and every volley carries one more bomb.
 *   KD3        Dark Iron Bombs: from 5 s, every 5 s (heroic 3 s from 3 s): 1 (heroic 2) plus one per blown keg, each at
 *              a different random player in the room (the tank included, never a stunned one, unmarked first), a 3 yd
 *              circle in 1.5 s: 30% (heroic 40%) Fire, no Weakened (s7 #28 A); heroic, the landing burns 6 s (15% per
 *              2 s). A landing within 1 yd of a lightable trail lights a spark there (ruling 49, the emote), unless
 *              the trail was stamped under 2.5 s ago (RF-CF m-5 option b, Tune::kStampGraceMs; logged why=grace).
 *   KD4        Shield Up: from 20 s, every 20 s, 6 s: the emote, every hit from his front half is zeroed (DamageTaken),
 *              the bots' tank-exempt 180 degree Frontal (no damage) sends them behind him.
 *   KD5        Shield Slam: from 6 s, every 12 s: 15% (heroic 25%) of the tank row, Physical, a 2 s stun rider; held
 *              while the tank is out of melee reach or a bomb is in the air on him, and its victim is no bomb target
 *              while the stun runs (R-1-B M-1, m-2).
 *   KD6        Melee: stock DamageModifier 3 on normal; heroic WP-H's override.
 *
 * Beats are timers (rule 11, NextDue); nothing holds the bombs (Light the Trail's bar is the only cast and the throws
 * are triggered), so the restart offset of every beat is its own cadence (RB-66). The bots' tank holds him off the
 * trails (a tank-only Park at kParkSpot); a burning trail's strip binds nobody (StripBinds). Every firing logs one
 * INFO line "stockade-build kam <mechanic> ..."; `.dbtest stockade kam <mechanic>` fires one (light, lightall, bombs,
 * trailbomb, blow, shield, slam) and `state` prints the clocks and the kegs.
 */

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Containers.h"
#include "Creature.h"
#include "CreatureTextMgr.h"
#include "DungeonKit.h"
#include "DungeonKitFields.h"
#include "HostageTricks.h"
#include "InstanceScript.h"
#include "KamLogic.h"
#include "Map.h"
#include "MechanicDescriptor.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "Random.h"
#include "ScriptedCreature.h"
#include "SpellInfo.h"
#include "StockadeKit.h"
#include "StockadeRework.h"
#include "StockadeTestCommand.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <memory>
#include <string>
#include <vector>

using namespace Acore::ChatCommands;
using namespace StockadeRework;
using namespace StockadeKam;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;

namespace
{
    char constexpr kKey[] = "kam";

    // The oldest transient handles (long resolved) are dropped past this; the lasting ones are held apart.
    std::size_t constexpr kLiveHandleCap = 48;
    uint32 constexpr kNever = std::numeric_limits<uint32>::max();

    Milliseconds Ms(uint32 ms)
    {
        return Milliseconds(ms);
    }

    void LogKd(char const* mechanic, std::string const& detail = {})
    {
        DungeonKit::LogMechanic(kLogDungeon, kKey, mechanic, detail);
    }

    bool CountsAsPlayer(Player const* player)
    {
        return player && player->IsInWorld() && player->IsAlive() && !player->IsGameMaster();
    }

    std::string Until(uint32 at, uint32 now)
    {
        if (at == kNever)
            return "never";
        if (!at)
            return "-";
        return at > now ? std::to_string(at - now) : std::string("0");
    }

    Position OnFloor(Vec2 p, float o = 0.f)
    {
        return Position(p.x, p.y, kTrailZ, o);
    }

    // The guards' lines: 301520's creature_text groups in Kam's band (30-39), said by the guard himself.
    void GuardLine(Creature* guard, uint8 group)
    {
        if (guard && guard->IsAlive() && sCreatureTextMgr->TextExist(guard->GetEntry(), group))
            sCreatureTextMgr->SendChat(guard, group);
    }
}

// Kam Deepfury 1666
struct boss_kam_deepfury_rework : public BossAI
{
    explicit boss_kam_deepfury_rework(Creature* creature)
        : BossAI(creature, BOSS_KAM), _arena(KamArena(), LeashOptions(kKey)), _room(KamArena()),
        _bounds(KamFloorBounds())
    {
    }

    static boss_kam_deepfury_rework* From(Map* map, ObjectGuid guid)
    {
        Creature* boss = map ? map->GetCreature(guid) : nullptr;
        if (!boss || !boss->IsAIEnabled)
            return nullptr;
        return dynamic_cast<boss_kam_deepfury_rework*>(boss->AI());
    }

    void Reset() override
    {
        Cleanup("reset");
        _Reset();
        ResetKegs();
    }

    void JustEngagedWith(Unit* who) override
    {
        BossAI::JustEngagedWith(who);
        if (!me->IsEngaged())
            return;     // BossAI evaded

        Cleanup("pull");    // a `.dbtest` mechanic out of combat may have left something behind
        _heroic = DungeonKit::IsHeroicMap(me);
        _engaged = true;
        _lightAt = Tune::kLightFirstMs;
        _bombAt = Tune::kBombFirstMs(_heroic);
        _shieldAt = Tune::kShieldFirstMs;
        _slamAt = Tune::kSlamFirstMs;
        _sparkMs = SparkMs(_heroic, 0);

        Talk(SAY_AGGRO);
        me->CastSpell(me, SPELL_DEFENSIVE_STANCE_STOCK, true);     // stock, cosmetic
        OnBossPull(me, kKey);
        BossMechanics::EncounterOptions options;
        options.bossStateId = BOSS_KAM;
        Mechanic::BeginEncounter(me, options);
        Describe();
        WatchKegs();
        DrawTrails();
        MakeRopes();
        Park();
        _arena.Engage(me);
        LogKd("engage", Acore::StringFormat("heroic={} who={} kegs={} guards={}", _heroic ? 1 : 0,
            who ? who->GetName() : "-", LiveKegs(), CountOf(LivingGuardMask())));
    }

    void EnterEvadeMode(EvadeReason why) override
    {
        LogKd("evade", Acore::StringFormat("reason={} lit={} stamped={} blown={} volleys={}", uint32(why),
            _lightings, _stamped, CountOf(BlownMask()), _volleys));
        Cleanup("evade");
        BossAI::EnterEvadeMode(why);    // Reset re-makes the kegs
        if (me->IsAlive())
            me->SetFullHealth();        // rule 47 (RB-71; R-1-B m-1: AC regenerates only out of combat)
    }

    void JustDied(Unit* killer) override
    {
        LogKd("death", Acore::StringFormat("killer={} lightings={} stamped={} blown={} volleys={} slams={} "
            "shields={} blocked={}", killer ? killer->GetName() : "-", _lightings, _stamped, CountOf(BlownMask()),
            _volleys, _slams, _shields, _blocked));
        BossAI::JustDied(killer);   // DONE: the instance commits the living guards (rule 39)
        Cleanup("death");
        FreeGuards();
    }

    // His kit units (the sparks, the look and landing stalkers) are tracked for the cleanup and kept passive; the
    // kegs are room dressing, kept apart (they outlive a pull and stand out of combat).
    void JustSummoned(Creature* summon) override
    {
        summon->SetReactState(REACT_PASSIVE);
        if (summon->GetEntry() == NPC_POWDER_KEG)
            return;
        summons.Summon(summon);
    }

    // KD4: every hit from his front half is blocked while Shield Up holds (DUMMY aura, rule 8: the script zeroes it).
    void DamageTaken(Unit* attacker, uint32& damage, DamageEffectType /*type*/, SpellSchoolMask /*school*/) override
    {
        if (!_shieldUntil || !damage || !attacker || attacker == me)
            return;
        if (!me->HasInArc(float(M_PI), attacker))
            return;
        _blocked += damage;
        damage = 0;
    }

    void DoAction(int32 action) override
    {
        if (!_engaged)
            return;
        switch (action)
        {
            case ACTION_TEST_LIGHT:
                _lightAt = _now;
                break;
            case ACTION_TEST_LIGHT_ALL:
                for (std::size_t i = 0; i < kKegCount; ++i)
                    if (LightableMask() & KegBit(i))
                        LightTrail(i, kTrails[i].Start(), "test", true);
                break;
            case ACTION_TEST_BOMBS:
                Volley("test");
                break;
            case ACTION_TEST_TRAIL_BOMB:
                for (std::size_t i = 0; i < kKegCount; ++i)
                    if (LightableMask() & KegBit(i))
                    {
                        float const half = DungeonKit::TrailLength(kTrails[i].Points()) / 2.f;
                        Bomb(OnFloor(DungeonKit::PointAlong(kTrails[i].Points(), half)), ObjectGuid::Empty);
                        break;
                    }
                break;
            case ACTION_TEST_BLOW:
                for (std::size_t i = 0; i < kKegCount; ++i)
                    if (LightableMask() & KegBit(i))
                    {
                        std::span<Vec2 const> const pts = kTrails[i].Points();
                        float const along = std::max(0.f, DungeonKit::TrailLength(pts) - 0.5f);
                        LightTrail(i, DungeonKit::PointAlong(pts, along), "test", false);
                        break;
                    }
                break;
            case ACTION_TEST_SHIELD:
                ShieldUp();
                break;
            case ACTION_TEST_SLAM:
                _slamAt = _now;
                _slamHoldUntil = 0;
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
            case DATA_TEST_LIT:
                return LitMask();
            case DATA_TEST_BLOWN:
                return CountOf(BlownMask());
            case DATA_TEST_STAMPED:
                return _stamped;
            case DATA_TEST_VOLLEYS:
                return _volleys;
            case DATA_TEST_ROUND:
                return _round;
            default:
                return 0;
        }
    }

    // `.dbtest stockade kam state`.
    std::string DescribeState() const
    {
        std::string kegs;
        for (std::size_t i = 0; i < kKegCount; ++i)
            kegs += Acore::StringFormat(" {}:{}/rope{}", i, _kegs[i].blown ? "blown" : (_kegs[i].lit ? "lit"
                : (_kegs[i].guid ? "live" : "-")), uint32(_kegs[i].ropeShown));
        std::string tricks;
        for (Generation const& g : _tricks)
            tricks += " [" + g.trick->Describe() + "]";
        return Acore::StringFormat("engaged={} heroic={} now={} | light in {} match in {} bombs in {} shield in {} "
            "(up {}) slam in {} | kegs{} guards={} | round={} spark_ms={} lightings={} stamped={} volleys={} "
            "slams={} blocked={} |{}", _engaged ? 1 : 0, _heroic ? 1 : 0, _now, Until(_lightAt, _now),
            Until(_matchAt, _now), Until(_bombAt, _now), Until(_shieldAt, _now), _shieldUntil ? 1 : 0,
            Until(_slamAt, _now), kegs, CountOf(LivingGuardMask()), _round, _sparkMs, _lightings, _stamped,
            _volleys, _slams, _blocked, tricks);
    }

    void UpdateAI(uint32 diff) override
    {
        StockadeRework::NoAssist(me);   // rule 29, LESSONS L1: every tick, before UpdateVictim
        UpdateKegWatch(diff);           // room dressing: in or out of combat
        if (!UpdateVictim())
            return;
        if (!_arena.Update(me, diff))
            return;     // off his room, or nobody in it for 10 s: evading
        if (!_engaged)
            return;

        // The fight clock, the sparks, the lobs and the landings move every tick, cast or not.
        _now += diff;
        for (Generation& g : _tricks)
            g.trick->Update(diff);
        DropIdleTricks();
        BurnRopes();
        UpdateThrows();
        UpdateLandings();
        UpdateShield();
        if (_now >= _parkRenewAt)
            Park();
        if (_matchAt && _now >= _matchAt)
            Match();
        if (_now >= _slamAt && _now >= _slamHoldUntil)
            Slam();     // before the volley: a Slam in a volley's tick keeps its victim out of it (R-1-B M-1)
        if (_now >= _bombAt)
        {
            Volley("timer");
            _bombAt = NextDue(_bombAt, Tune::kBombEveryMs(_heroic), _now);
        }
        if (_now >= _shieldAt)
            ShieldUp();
        if (me->HasUnitState(UNIT_STATE_CASTING))
            return;     // Light the Trail's bar (every other cast of his is triggered)

        if (_now >= _lightAt)
            StartLight();
        DoMeleeAttackIfReady();
    }

    // ---- the trick's end (from a trick's Update, in his tick; never a registry callback) ------------------------

    void SparkEnded(ObjectGuid victim, HostageTricks::Outcome outcome)
    {
        std::size_t const i = KegOfGuard(victim);
        if (i >= kKegCount)
            return;
        _kegs[i].lit = false;
        if (_cleaning || outcome == HostageTricks::Outcome::Cleared || outcome == HostageTricks::Outcome::Stopped)
            return;
        if (outcome == HostageTricks::Outcome::Saved)
        {
            ++_stamped;
            _kegs[i].savedAt = _now;    // m-5: safe from a bomb relight for Tune::kStampGraceMs
            if (_engaged)
            {
                DrawStrip(i);   // lightable again: the strip binds again
                SetRope(i, RopeSegmentsMask(_kegs[i].rope.size()));     // PT1: the rope comes back on a stamp
            }
            return;
        }
        KegBlown(i);
    }

private:
    struct Keg
    {
        ObjectGuid guid;        // the Powder Keg (room dressing)
        ObjectGuid guard;       // its Captured Stockade Guard (trio 2, guard i) at the last watch
        bool blown = false;
        bool lit = false;       // a spark runs to it
        bool warned = false;    // the guard's "The fuse!" said this pull
        uint32 savedAt = 0;     // the fight clock at its last stamp (m-5's grace; 0: none this pull)
        std::vector<MechanicHandle> strip;  // its trail's registry lines (the fight; not drawn since PT1)
        std::vector<ObjectGuid> rope;       // PT1: the Chain Anchors at its trail's points (the fight)
        uint8 ropeShown = 0;                // PT1: the rope segments drawn now (bit s: point s to s + 1)
        uint32 litAt = 0;                   // PT1: its spark's lighting (the fight clock), for the burn
        float litAlong = 0.f;               // ... the lighting spot, yd along the trail
        uint32 litSparkMs = 0;              // ... and that spark's whole-trail time
    };

    struct Generation
    {
        uint32 sparkMs = 0;
        std::unique_ptr<HostageTricks::KegSpark> trick;
    };

    struct Throw
    {
        ObjectGuid stalker;
        uint32 at = 0;
    };

    struct Landing
    {
        Position at;
        uint32 landAt = 0;
        ObjectGuid target;
    };

    // ---- picks ---------------------------------------------------------------------------------------------------

    // The players of the fight: alive, not GMs, in combat with him, in his room (rule 5).
    std::vector<Player*> FightPlayers() const
    {
        std::vector<Player*> out;
        for (auto const& ref : me->GetMap()->GetPlayers())
        {
            Player* player = ref.GetSource();
            if (CountsAsPlayer(player) && me->IsInCombatWith(player)
                && _room.Contains(DungeonKit::PlaneOf(player), player->GetPositionZ()))
                out.push_back(player);
        }
        return out;
    }

    static GuidSet GuidsOf(std::vector<Player*> const& players)
    {
        GuidSet out;
        for (Player* p : players)
            out.insert(p->GetGUID());
        return out;
    }

    // ---- the kegs and the guards (room dressing; RB-3: guards by the instance's guid data, never by distance) ----

    std::array<Creature*, kGuardsPerTrio> Guards() const
    {
        InstanceScript* instance = StockadeInstance(me);
        if (!instance)
            return {};
        return TrioGuards(instance, kKamTrio);
    }

    uint8 LivingGuardMask() const
    {
        uint8 mask = 0;
        std::array<Creature*, kGuardsPerTrio> const guards = Guards();
        for (std::size_t i = 0; i < kKegCount; ++i)
            if (guards[i] && guards[i]->IsAlive())
                mask = uint8(mask | KegBit(i));
        return mask;
    }

    uint8 BlownMask() const
    {
        uint8 mask = 0;
        for (std::size_t i = 0; i < kKegCount; ++i)
            if (_kegs[i].blown)
                mask = uint8(mask | KegBit(i));
        return mask;
    }

    uint8 LitMask() const
    {
        uint8 mask = 0;
        for (std::size_t i = 0; i < kKegCount; ++i)
            if (_kegs[i].lit)
                mask = uint8(mask | KegBit(i));
        return mask;
    }

    // A trail a match or a bomb can light: its guard lives, its keg stands, no spark runs on it.
    uint8 LightableMask() const
    {
        return uint8(LivingGuardMask() & ~BlownMask() & ~LitMask() & kAllKegs);
    }

    // RF-CF m-5: the trails stamped less than Tune::kStampGraceMs ago (a bomb landing cannot light them).
    uint8 StampGraceMask() const
    {
        uint8 mask = 0;
        for (std::size_t i = 0; i < kKegCount; ++i)
            if (InStampGrace(_kegs[i].savedAt, _now))
                mask = uint8(mask | KegBit(i));
        return mask;
    }

    uint32 LiveKegs() const
    {
        uint32 n = 0;
        for (Keg const& k : _kegs)
            if (k.guid && !k.blown)
                ++n;
        return n;
    }

    std::size_t KegOfGuard(ObjectGuid guard) const
    {
        for (std::size_t i = 0; i < kKegCount; ++i)
            if (guard && _kegs[i].guard == guard)
                return i;
        return kKegCount;
    }

    Position KegSpot(std::size_t i) const
    {
        Point3 const& p = kKamKegs[i];
        return Position(p.x, p.y, p.z, p.o);
    }

    void UpdateKegWatch(uint32 diff)
    {
        if (_kegWatchMs > diff)
        {
            _kegWatchMs -= diff;
            return;
        }
        _kegWatchMs = Tune::kKegWatchMs;
        WatchKegs();
    }

    // Each standing keg exists and chains its bound guard (the instance summons the guards and re-binds them at a
    // wipe; the chain is the kegs'). A blown keg stays broken until his reset.
    void WatchKegs()
    {
        if (!me->IsAlive() || !me->IsInWorld())
            return;
        std::array<Creature*, kGuardsPerTrio> const guards = Guards();
        for (std::size_t i = 0; i < kKegCount; ++i)
        {
            Keg& k = _kegs[i];
            Creature* keg = k.guid ? me->GetMap()->GetCreature(k.guid) : nullptr;
            if (!keg)
            {
                k.guid.Clear();
                if (TempSummon* made = me->SummonCreature(NPC_POWDER_KEG, KegSpot(i), TEMPSUMMON_MANUAL_DESPAWN))
                {
                    keg = made;
                    k.guid = made->GetGUID();
                    if (k.blown)
                        made->SetDisplayId(Tune::kBrokenKegDisplay, Tune::kBrokenKegScale);
                }
            }
            Creature* guard = guards[i];
            if (guard && guard->IsAlive())
                k.guard = guard->GetGUID();
            if (!keg || k.blown || !guard || !guard->IsAlive() || !guard->HasAura(SPELL_SHACKLED))
                continue;
            if (!guard->HasAura(SPELL_CHAINED, keg->GetGUID()))
                keg->AddAura(SPELL_CHAINED, guard);
        }
    }

    // His reset: the kegs go and stand again whole at the next watch (the guards come back with the instance).
    void ResetKegs()
    {
        for (Keg& k : _kegs)
        {
            if (k.guid)
                if (Creature* keg = me->GetMap() ? me->GetMap()->GetCreature(k.guid) : nullptr)
                    keg->DespawnOrUnsummon();
            k = Keg{};
        }
        _kegWatchMs = 0;
    }

    // His death: the living guards are freed (the instance committed them at DONE and takes their bodies 8 s later);
    // one of them says so; the kegs leave with them.
    void FreeGuards()
    {
        bool spoke = false;
        for (Creature* guard : Guards())
        {
            if (!guard || !guard->IsAlive())
                continue;
            ReleaseShackles(guard);
            if (!spoke)
            {
                GuardLine(guard, SAY_GUARD_FREED);
                spoke = true;
            }
        }
        for (Keg& k : _kegs)
            if (k.guid)
                if (Creature* keg = me->GetMap()->GetCreature(k.guid))
                    keg->DespawnOrUnsummon(Milliseconds(kTrioReleaseMs));
    }

    // ---- the park (the bots' tank holds him between trails 1 and 3) ------------------------------------------------

    void Park()
    {
        if (_park)
            Mechanic::Cancel(me, _park);
        BossMechanics::Eligibility tankOnly;
        tankOnly.roles = BossMechanics::Role::Tank;
        MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(OnFloor(kParkSpot)), kParkYd,
            Ms(Tune::kParkMs));
        ref.Park(me).NoTelegraph().Eligible(tankOnly).Within(_bounds).Tag(TAG_PARK);
        _park = ref.Handle();
        _parkRenewAt = _now + Tune::kParkRenewMs;
    }

    // ---- the trail strips (F22) ------------------------------------------------------------------------------------

    void DrawTrails()
    {
        for (std::size_t i = 0; i < kKegCount; ++i)
            DrawStrip(i);
    }

    // Trail i's strip, registered again whenever its spark starts or is stamped. While a spark runs on it the strip
    // binds nobody (StripBinds, CLEAR1 DIAG Q4): a burning trail cannot be lit again, and the stamper's claim lies
    // wholly on the strip (ClaimClearsStrip), so a binding strip left every claim "not-reached". PT1 (user
    // 2026-12-18): it is not drawn (NoTelegraph; the rope is the trail's look), the bots read it all the same.
    void DrawStrip(std::size_t i)
    {
        ClearStrip(i);
        if (_kegs[i].blown)
            return;
        bool const binds = StripBinds(_kegs[i].lit);
        std::span<Vec2 const> const pts = kTrails[i].Points();
        for (std::size_t s = 0; s + 1 < pts.size(); ++s)
        {
            MechanicRef ref = Mechanic::Line(me, BossMechanics::Anchor(OnFloor(pts[s])),
                BossMechanics::Anchor(OnFloor(pts[s + 1])), Tune::kTrailWidthYd, Ms(Tune::kTrailTickMs));
            ref.Persistent(Ms(Tune::kTrailLifeMs), Ms(Tune::kTrailTickMs)).Damage(0.f).NoFillTimer().Crossable()
                .NoTelegraph().Within(_bounds).Tag(TAG_TRAIL);
            if (!binds)
            {
                BossMechanics::Eligibility nobody;
                nobody.roles = BossMechanics::Role::None;   // BM's "nobody: never a hazard, never hits"
                ref.Eligible(nobody);
            }
            if (ref.Handle())
                _kegs[i].strip.push_back(ref.Handle());
        }
    }

    void ClearStrip(std::size_t i)
    {
        for (MechanicHandle const& h : _kegs[i].strip)
            Mechanic::Cancel(me, h);
        _kegs[i].strip.clear();
    }

    // ---- PT1 the fuse rope (user 2026-12-18) ------------------------------------------------------------------------

    // A Chain Anchor at every point of every standing trail (his summons: gone with the fight), the whole rope shown.
    void MakeRopes()
    {
        uint32 anchors = 0;
        for (std::size_t i = 0; i < kKegCount; ++i)
        {
            Keg& k = _kegs[i];
            k.rope.clear();
            k.ropeShown = 0;
            if (k.blown)
                continue;

            for (Vec2 const& p : kTrails[i].Points())
            {
                TempSummon* anchor = me->SummonCreature(NPC_CHAIN_ANCHOR, OnFloor(p), TEMPSUMMON_MANUAL_DESPAWN);
                k.rope.push_back(anchor ? anchor->GetGUID() : ObjectGuid::Empty);
                anchors += anchor ? 1 : 0;
            }
            SetRope(i, RopeSegmentsMask(k.rope.size()));
        }
        LogKd("rope", Acore::StringFormat("anchors={} shown:{} {} {}", anchors, uint32(_kegs[0].ropeShown),
            uint32(_kegs[1].ropeShown), uint32(_kegs[2].ropeShown)));
    }

    // Trail i's rope segments to `want`: segment s is the anchor at point s + 1 holding the rope from the one at s.
    void SetRope(std::size_t i, uint8 want)
    {
        Keg& k = _kegs[i];
        for (std::size_t s = 0; s + 1 < k.rope.size(); ++s)
        {
            uint8 const bit = uint8(1u << s);
            if (bool(want & bit) == bool(k.ropeShown & bit))
                continue;

            Creature* from = me->GetMap()->GetCreature(k.rope[s]);
            Creature* to = me->GetMap()->GetCreature(k.rope[s + 1]);
            if (!from || !to)
                continue;

            if (want & bit)
                from->AddAura(SPELL_FUSE_ROPE, to);
            else
                to->RemoveAurasDueToSpell(SPELL_FUSE_ROPE, from->GetGUID());
            k.ropeShown = uint8(k.ropeShown ^ bit);
        }
    }

    // A burning trail's rope goes segment by segment behind its spark (BurnedSegments: the spark's own clock).
    void BurnRopes()
    {
        for (std::size_t i = 0; i < kKegCount; ++i)
        {
            Keg const& k = _kegs[i];
            if (!k.lit || k.blown || k.rope.empty())
                continue;

            uint8 const all = RopeSegmentsMask(k.rope.size());
            uint8 const burned = BurnedSegments(kTrails[i].Points(), k.litAlong, k.litSparkMs, _now - k.litAt);
            uint8 const want = uint8(all & ~burned);
            if (want != k.ropeShown)
            {
                SetRope(i, want);
                LogKd("rope-burn", Acore::StringFormat("trail={} shown={} burned={}", i, uint32(_kegs[i].ropeShown),
                    uint32(burned)));
            }
        }
    }

    // ---- KD1 Light the Trail ---------------------------------------------------------------------------------------

    void StartLight()
    {
        uint8 const lightable = LightableMask();
        if (!lightable)
        {
            if (!(LivingGuardMask() & ~BlownMask() & kAllKegs))
            {
                _lightAt = kNever;      // SP: capped by the three kegs
                LogKd("light-cap", "no guard left on a standing keg");
            }
            else
                _lightAt = _now + Tune::kHoldGapMs;     // every living trail already burns: soon again
            return;
        }
        SpellCastResult const result = me->CastSpell(me, SPELL_LIGHT_THE_TRAIL, false);
        if (result != SPELL_CAST_OK)
        {
            _lightAt = _now + Tune::kCastRetryMs;   // rule 15
            LogKd("light-refused", Acore::StringFormat("result={}", uint32(result)));
            return;
        }
        Talk(SAY_LIGHT);
        _matchAt = _now + Tune::kLightCastMs;   // the match lands as the bar ends (the registry, not the cast, owns it)
        _lightAt = NextDue(_lightAt, Tune::kLightEveryMs(_heroic), _now);
    }

    // The match: normal one lightable trail, heroic every one; heroic also the flash on everyone.
    void Match()
    {
        _matchAt = 0;
        _sparkMs = SparkMs(_heroic, _round);
        if (SparkAtFloor(_heroic, _round))
            LogKd("spark-floor", Acore::StringFormat("round={} spark_ms={} (rule 48 technical ceiling)", _round,
                _sparkMs));
        std::vector<std::size_t> const picks = LightPicks(_heroic, LightableMask(), urand(0, 0xFFFF));
        std::string names;
        uint32 lit = 0;
        for (std::size_t i : picks)
            if (LightTrail(i, kTrails[i].Start(), "match", true))
            {
                ++lit;
                names += Acore::StringFormat(" {}", i);
            }
        if (_heroic)
        {
            std::vector<Player*> const players = FightPlayers();
            if (!players.empty())
            {
                DungeonKit::RegistryHitSpec hit;
                hit.pct = Tune::kMatchFlashPct;
                hit.tankPct = Tune::kMatchFlashPct;
                hit.school = SPELL_SCHOOL_FIRE;
                hit.spellId = SPELL_MATCH_FLASH;
                hit.weakened = false;   // unavoidable: the heroic's group damage floor
                hit.tag = TAG_MATCH_FLASH;
                Track(DungeonKit::RegistryHit(me, GuidsOf(players), hit));
            }
            ++_round;
        }
        ++_lightings;
        LogKd("light", Acore::StringFormat("lighting={} heroic={} lit={} trails:{} spark_ms={} round={}", _lightings,
            _heroic ? 1 : 0, lit, names, _sparkMs, _round));
    }

    HostageTricks::KegSpark& TrickFor(uint32 sparkMs)
    {
        for (Generation& g : _tricks)
            if (g.sparkMs == sparkMs)
                return *g.trick;
        HostageTricks::KegSparkSpec spec;
        spec.bossKey = kKey;
        spec.within = _bounds;
        Map* map = me->GetMap();
        ObjectGuid const boss = me->GetGUID();
        spec.onEnd = [map, boss](ObjectGuid victim, HostageTricks::Outcome outcome)
        {
            if (boss_kam_deepfury_rework* ai = From(map, boss))
                ai->SparkEnded(victim, outcome);
        };
        spec.kegEntry = 0;      // his kegs stand (room dressing)
        spec.sparkEntry = NPC_POWDER_SPARK;
        spec.sparkMs = sparkMs;
        spec.stampPct = Tune::kStampPct(_heroic);
        spec.singedStampPct = _heroic ? Tune::kSingedStampPct : Tune::kStampPct(_heroic);   // equal: no Singed
        spec.blastRadiusYd = Tune::kBlastYd;
        spec.blastPct = Tune::kBlastPct(_heroic);
        spec.blastWeakened = Tune::kBlastWeakened;
        spec.blastAllPct = Tune::kShakePct(_heroic);
        _tricks.push_back(Generation{ sparkMs, HostageTricks::MakeKegSpark(me, spec) });
        return *_tricks.back().trick;
    }

    // A heroic round's speed has its own trick; an older one goes once its sparks are out.
    void DropIdleTricks()
    {
        _tricks.erase(std::remove_if(_tricks.begin(), _tricks.end(), [this](Generation const& g)
        {
            return g.sparkMs != _sparkMs && !g.trick->SparksRunning();
        }), _tricks.end());
    }

    // A spark from `from` on trail i to keg i (the match at the start, a bomb mid-trail, a test next to the keg).
    bool LightTrail(std::size_t i, Vec2 from, char const* why, bool throwMatch)
    {
        if (!(LightableMask() & KegBit(i)))
            return false;
        Creature* guard = Guards()[i];
        if (!guard || !guard->IsAlive())
            return false;
        _kegs[i].guard = guard->GetGUID();
        if (!TrickFor(_sparkMs).Light(guard, KegSpot(i), OnFloor(from)))
            return false;
        _kegs[i].lit = true;
        DrawStrip(i);       // burning: the strip binds nobody while the spark runs (StripBinds)
        _kegs[i].litAt = _now;      // PT1: the rope burns behind the spark from here
        _kegs[i].litAlong = DungeonKit::NearestOnTrail(kTrails[i].Points(), from).along;
        _kegs[i].litSparkMs = _sparkMs;
        if (throwMatch)
            if (TempSummon* stalker = me->SummonCreature(NPC_FIRE_STALKER, OnFloor(from), TEMPSUMMON_TIMED_DESPAWN,
                Tune::kBombStalkerMs))
                me->CastSpell(stalker, SPELL_MATCH_THROW, true);
        if (!_kegs[i].warned)
        {
            _kegs[i].warned = true;
            GuardLine(guard, SAY_GUARD_FUSE);
        }
        LogKd("trail-lit", Acore::StringFormat("trail={} why={} from=({:.1f},{:.1f}) spark_ms={}", i, why, from.x,
            from.y, _sparkMs));
        return true;
    }

    // ---- KD2 the blown keg -----------------------------------------------------------------------------------------

    void KegBlown(std::size_t i)
    {
        Keg& k = _kegs[i];
        if (k.blown)
            return;
        k.blown = true;
        ClearStrip(i);      // a dead trail cannot be lit again: standing on it is safe
        SetRope(i, 0);      // PT1: its rope is gone (burned to the keg)
        if (InstanceScript* instance = StockadeInstance(me))
            ReportHostageLost(instance, HostageBit(kKamTrio, uint32(i)));   // rule 39 (its death counts too)
        if (Creature* keg = k.guid ? me->GetMap()->GetCreature(k.guid) : nullptr)
        {
            keg->RemoveAurasDueToSpell(SPELL_CHAINED);
            keg->SetDisplayId(Tune::kBrokenKegDisplay, Tune::kBrokenKegScale);     // rule 4: one call
        }
        Talk(SAY_KEG_BLOWN);

        float const pct = Tune::kFloorPct(_heroic);
        Position const keg = KegSpot(i);
        {
            MechanicRef ref = Mechanic::Zone(me, BossMechanics::Shapes::Cone(BossMechanics::Anchor(keg),
                Tune::kFloorDeg, Tune::kFloorYd), Ms(Tune::kFloorTickMs));
            ref.Persistent(Ms(Tune::kFloorLifeMs), Ms(Tune::kFloorTickMs)).Damage(pct).TankDamage(pct)
                .School(SPELL_SCHOOL_FIRE).Spell(SPELL_BURNING_FLOOR).NoFillTimer().Within(_bounds)
                .Tag(TAG_BURNING_FLOOR);
            if (ref.Handle())
                _lasting.push_back(ref.Handle());   // the fight: canceled by the cleanup, not through _live
        }
        Vec2 const look = DungeonKit::Advance(KegXY(i), KegFacing(i), Tune::kFloorLookAheadYd);
        if (TempSummon* stalker = me->SummonCreature(NPC_FIRE_STALKER, OnFloor(look, KegFacing(i)),
            TEMPSUMMON_MANUAL_DESPAWN))
            stalker->CastSpell(stalker, SPELL_BURNING_FLOOR_LOOK, true);
        LogKd("keg-blown", Acore::StringFormat("keg={} floor={:.1f} blown={} bombs_per_volley={}", i, pct,
            CountOf(BlownMask()), Tune::kBombBase(_heroic) + CountOf(BlownMask())));
    }

    // ---- KD3 Dark Iron Bombs ---------------------------------------------------------------------------------------

    void Volley(char const* why)
    {
        std::vector<Player*> players = FightPlayers();
        // Never a stunned player, nor the Slam's victim while his stun runs (it lands a tick after the Slam: R-1-B
        // M-1), never the same player twice, unmarked first (rule 46).
        players.erase(std::remove_if(players.begin(), players.end(), [this](Player* p)
        {
            return p->HasUnitState(UNIT_STATE_STUNNED)
                || (p->GetGUID() == _slamVictim && BombSkipsSlamVictim(_now, _slamGuardUntil));
        }), players.end());
        if (players.empty())
            return;
        Acore::Containers::RandomShuffle(players);
        std::stable_partition(players.begin(), players.end(), [this](Player* p) { return !Marked(p->GetGUID()); });
        uint32 const want = Tune::kBombBase(_heroic) + CountOf(BlownMask());
        uint32 const count = BombCount(_heroic, BlownMask(), uint32(players.size()));
        if (count < want)
            LogKd("bomb-ceiling", Acore::StringFormat("want={} players={} (rule 48: one bomb a player)", want,
                players.size()));
        std::string names;
        for (uint32 n = 0; n < count; ++n)
        {
            Bomb(players[n]->GetPosition(), players[n]->GetGUID());
            names += Acore::StringFormat(" {}", players[n]->GetName());
        }
        ++_volleys;
        LogKd("bombs", Acore::StringFormat("why={} volley={} count={} pct={:.1f}:{}", why, _volleys, count,
            Tune::kBombPct(_heroic), names));
    }

    void Bomb(Position const& at, ObjectGuid target)
    {
        float const pct = Tune::kBombPct(_heroic);
        {
            MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(at), Tune::kBombYd, Ms(Tune::kBombFlightMs));
            ref.Damage(pct).TankDamage(pct).School(SPELL_SCHOOL_FIRE).Spell(SPELL_BOMB_HIT)
                .Color(BossMechanics::Color::Red).Within(_bounds).Tag(TAG_BOMB);
            if (Tune::kBombWeakened)
                ref.Weakened();
            Track(ref.Handle());
        }
        if (TempSummon* stalker = me->SummonCreature(NPC_FIRE_STALKER, at, TEMPSUMMON_TIMED_DESPAWN,
            Tune::kBombStalkerMs))
        {
            uint32 const delay = ThrowDelayMs(me->GetExactDist2d(at.GetPositionX(), at.GetPositionY()));
            if (delay)
                _throws.push_back(Throw{ stalker->GetGUID(), _now + delay });
            else
                me->CastSpell(stalker, SPELL_BOMB_THROW, true);
        }
        _landings.push_back(Landing{ at, _now + Tune::kBombFlightMs, target });
    }

    bool Marked(ObjectGuid player) const
    {
        for (Landing const& l : _landings)
            if (l.target == player)
                return true;
        return false;
    }

    // The lobs leave so they land with their circles (look only: the circles own the hits).
    void UpdateThrows()
    {
        for (auto it = _throws.begin(); it != _throws.end();)
        {
            if (_now < it->at)
            {
                ++it;
                continue;
            }
            if (Creature* stalker = me->GetMap()->GetCreature(it->stalker))
                me->CastSpell(stalker, SPELL_BOMB_THROW, true);
            it = _throws.erase(it);
        }
    }

    // A landing within 1 yd of a lightable trail lights a spark at its foot (ruling 49), unless that trail is inside
    // its stamp grace (m-5, BombLightableMask); heroic, the landing burns.
    void UpdateLandings()
    {
        std::vector<Landing> landed;
        for (auto it = _landings.begin(); it != _landings.end();)
        {
            if (_now < it->landAt)
            {
                ++it;
                continue;
            }
            landed.push_back(*it);
            it = _landings.erase(it);
        }
        for (Landing const& l : landed)
        {
            Vec2 const p{ l.at.GetPositionX(), l.at.GetPositionY() };
            uint8 const grace = StampGraceMask();
            std::size_t const i = TrailLitByLanding(p, BombLightableMask(LightableMask(), grace));
            if (i < kKegCount && LightTrail(i, LandingFoot(i, p), "bomb", false))
                Talk(EMOTE_BOMB_LIGHTS);
            else if (i >= kKegCount)
            {
                // m-5: a landing on a trail inside its stamp grace lights nothing; say so.
                std::size_t const spared = TrailLitByLanding(p, uint8(LightableMask() & grace));
                if (spared < kKegCount)
                    LogKd("trail-lit", Acore::StringFormat("refused why=grace trail={} at=({:.1f},{:.1f}) "
                        "since_stamp_ms={}", spared, p.x, p.y, _now - _kegs[spared].savedAt));
            }
            if (_heroic)
            {
                DungeonKit::LingerSpec fire;
                fire.duration = Ms(Tune::kBombFireMs);
                fire.tick = Ms(Tune::kBombFireTickMs);
                fire.pct = Tune::kBombFirePct;
                fire.school = SPELL_SCHOOL_FIRE;
                fire.spellId = SPELL_BOMB_FIRE;
                fire.slow = false;
                fire.tag = TAG_BOMB_FIRE;
                Track(DungeonKit::Linger(me, BossMechanics::Shapes::Circle(BossMechanics::Anchor(l.at),
                    Tune::kBombYd), fire).TankDamage(Tune::kBombFirePct).Within(_bounds).Handle());
                if (TempSummon* stalker = me->SummonCreature(NPC_FIRE_STALKER, l.at, TEMPSUMMON_TIMED_DESPAWN,
                    Tune::kBombFireMs))
                    stalker->CastSpell(stalker, SPELL_BOMB_FIRE_LOOK, true);
            }
        }
    }

    // ---- KD4 Shield Up ---------------------------------------------------------------------------------------------

    void ShieldUp()
    {
        _shieldAt = NextDue(_shieldAt, Tune::kShieldEveryMs, _now);
        if (_shieldUntil)
            return;     // a test raise during one: the timer moves on
        me->CastSpell(me, SPELL_SHIELD_UP_FLASH, true);
        me->AddAura(SPELL_SHIELD_UP, me);
        Talk(EMOTE_SHIELD_UP);
        _shieldUntil = _now + Tune::kShieldMs;
        MechanicRef ref = Mechanic::Cone(me, me, Tune::kShieldArcDeg, Tune::kShieldFrontYd,
            Ms(Tune::kShieldFrontWarnMs), BossMechanics::TankExempt::Yes);
        ref.Persistent(Ms(Tune::kShieldMs - Tune::kShieldFrontWarnMs), Ms(Tune::kShieldFrontTickMs)).Damage(0.f)
            .NoTelegraph().Within(_bounds).Tag(TAG_SHIELD_FRONT);
        _shieldFront = ref.Handle();
        ++_shields;
        LogKd("shield-up", Acore::StringFormat("count={} ms={}", _shields, Tune::kShieldMs));
    }

    void UpdateShield()
    {
        if (!_shieldUntil || _now < _shieldUntil)
            return;
        DropShield();
    }

    void DropShield()
    {
        _shieldUntil = 0;
        me->RemoveAurasDueToSpell(SPELL_SHIELD_UP);
        if (_shieldFront)
            Mechanic::Cancel(me, _shieldFront);
        _shieldFront = {};
    }

    // ---- KD5 Shield Slam -------------------------------------------------------------------------------------------

    // A melee ability: held while the tank is out of reach (R-1-B m-2: away stamping) or a bomb is in the air on him
    // (M-1), retried every kCastRetryMs on its own cadence (rule 11: NextDue from the due time once it lands).
    void Slam()
    {
        Unit* victim = me->GetVictim();
        if (!victim)
        {
            _slamAt = NextDue(_slamAt, Tune::kSlamEveryMs, _now);
            return;
        }
        SlamHold const hold = SlamHoldFor(me->IsWithinMeleeRange(victim), Marked(victim->GetGUID()));
        if (hold != SlamHold::None)
        {
            _slamHoldUntil = _now + Tune::kCastRetryMs;
            if (!_slamHoldLogged)
            {
                _slamHoldLogged = true;     // once per due Slam, not every retry
                LogKd("slam-held", Acore::StringFormat("target={} why={}", victim->GetName(), SlamHoldName(hold)));
            }
            return;
        }
        _slamAt = NextDue(_slamAt, Tune::kSlamEveryMs, _now);
        _slamHoldUntil = 0;
        _slamHoldLogged = false;
        _slamVictim = victim->GetGUID();
        _slamGuardUntil = _now + Tune::kSlamBombGuardMs;
        float const pct = Tune::kSlamPct(_heroic);
        if (Player* player = victim->ToPlayer())
        {
            DungeonKit::RegistryHitSpec hit;
            hit.pct = pct;
            hit.tankPct = pct;
            hit.school = SPELL_SCHOOL_NORMAL;
            hit.spellId = SPELL_SHIELD_SLAM;
            hit.weakened = false;   // SP KD5 Penalty: none
            hit.rider = SPELL_SHIELD_SLAM_STUN;
            hit.tag = TAG_SLAM;
            Track(DungeonKit::RegistryHit(me, GuidSet{ player->GetGUID() }, hit));
        }
        else
            me->CastSpell(victim, SPELL_SHIELD_SLAM_STUN, true);    // a pet tank: the stun only (no reference row)
        ++_slams;
        LogKd("slam", Acore::StringFormat("target={} pct={:.1f} count={}", victim->GetName(), pct, _slams));
    }

    // ---- descriptor, bookkeeping, cleanup --------------------------------------------------------------------------

    // Boss data (SP "Boss data"; the kick table): no kill order, no interrupt, no dispel (Singed is not dispellable).
    void Describe()
    {
        Mechanic::Describe(me, BossMechanics::Descriptor{});
    }

    // The oldest handle is dropped without a cancel: at these cadences it resolved long ago (a bomb lives 1.5 s, a
    // heroic fire 6 s, a hit one tick; a heroic 3 s volley adds at most a dozen, so 48 span about 12 s), and Cleanup
    // cancels the rest.
    void Track(MechanicHandle handle)
    {
        if (!handle)
            return;
        if (_live.size() >= kLiveHandleCap)
            _live.erase(_live.begin());
        _live.push_back(handle);
    }

    // RB-1: everything of the pull in one place: the tricks (sparks, blasts), the registry handles (bombs, fires, the
    // burning floors, the strips, the shield's front, the park), the look stalkers and the rope anchors (his summons),
    // the pending lobs and landings, the shield aura, every player's Singed, the clocks and counters, the leash. The
    // kegs are room dressing (Reset re-makes them; a pull keeps them).
    void Cleanup(char const* why)
    {
        _cleaning = true;
        for (Generation& g : _tricks)
            g.trick->Clear();
        _tricks.clear();
        _cleaning = false;
        for (MechanicHandle const& handle : _live)
            Mechanic::Cancel(me, handle);
        _live.clear();
        for (MechanicHandle const& handle : _lasting)
            Mechanic::Cancel(me, handle);
        _lasting.clear();
        for (std::size_t i = 0; i < kKegCount; ++i)
        {
            ClearStrip(i);
            _kegs[i].lit = false;
            _kegs[i].warned = false;
            _kegs[i].rope.clear();      // the anchors are his summons (DespawnAll below)
            _kegs[i].ropeShown = 0;
        }
        if (_park)
            Mechanic::Cancel(me, _park);
        _park = {};
        DropShield();
        _throws.clear();
        _landings.clear();
        summons.DespawnAll();
        uint32 cleared = 0;
        if (Map* map = me->FindMap())
            for (auto const& ref : map->GetPlayers())
                if (Player* player = ref.GetSource())
                    if (player->HasAura(SPELL_SINGED))
                    {
                        player->RemoveAurasDueToSpell(SPELL_SINGED);
                        ++cleared;
                    }
        bool const was = _engaged;
        _engaged = false;
        _now = 0;
        _lightAt = 0;
        _matchAt = 0;
        _bombAt = 0;
        _shieldAt = 0;
        _slamAt = 0;
        _slamHoldUntil = 0;
        _slamGuardUntil = 0;
        _slamHoldLogged = false;
        _slamVictim.Clear();
        _parkRenewAt = 0;
        _round = 0;
        _sparkMs = Tune::kSparkMs;
        _lightings = 0;
        _stamped = 0;
        _volleys = 0;
        _slams = 0;
        _shields = 0;
        _blocked = 0;
        _arena.Reset();
        if (was || cleared)
            LogKd("cleanup", Acore::StringFormat("why={} singed-cleared={}", why, cleared));
    }

    DungeonKit::ArenaGuard _arena;
    Arena _room;
    BossMechanics::SpotBounds _bounds;
    std::array<Keg, kKegCount> _kegs{};
    std::vector<Generation> _tricks;
    std::vector<Throw> _throws;
    std::vector<Landing> _landings;
    std::vector<MechanicHandle> _live;
    std::vector<MechanicHandle> _lasting;
    MechanicHandle _park;
    MechanicHandle _shieldFront;
    uint32 _kegWatchMs = 0;
    uint32 _now = 0;            // the fight clock
    uint32 _lightAt = 0;
    uint32 _matchAt = 0;        // the match lands (0: none pending)
    uint32 _bombAt = 0;
    uint32 _shieldAt = 0;
    uint32 _shieldUntil = 0;    // 0: down
    uint32 _slamAt = 0;
    uint32 _slamHoldUntil = 0;  // a held Slam retries then (out of reach, a bomb in the air on the tank)
    uint32 _slamGuardUntil = 0; // the Slam's victim is no bomb target until then (R-1-B M-1)
    ObjectGuid _slamVictim;
    uint32 _parkRenewAt = 0;
    uint32 _round = 0;          // heroic: the lightings so far (the spark speeds up per round)
    uint32 _sparkMs = Tune::kSparkMs;
    uint32 _lightings = 0;
    uint32 _stamped = 0;
    uint32 _volleys = 0;
    uint32 _slams = 0;
    uint32 _shields = 0;
    uint64 _blocked = 0;
    bool _heroic = false;
    bool _engaged = false;
    bool _cleaning = false;
    bool _slamHoldLogged = false;
};

namespace
{
    boss_kam_deepfury_rework* KamAI(ChatHandler* handler)
    {
        Creature* boss = StockadeTest::FindBoss(handler, NPC_KAM);
        if (!boss)
            return nullptr;
        auto* ai = boss->IsAIEnabled ? dynamic_cast<boss_kam_deepfury_rework*>(boss->AI()) : nullptr;
        if (!ai)
            handler->SendErrorMessage("Kam Deepfury does not run boss_kam_deepfury_rework.");
        return ai;
    }

    bool Fire(ChatHandler* handler, int32 action, char const* what)
    {
        boss_kam_deepfury_rework* ai = KamAI(handler);
        if (!ai)
            return false;
        if (!ai->GetData(DATA_TEST_ENGAGED))
        {
            handler->SendErrorMessage("Kam Deepfury is not in combat: pull him first.");
            return false;
        }
        ai->DoAction(action);
        handler->PSendSysMessage("kam {}: fired. {}", what, ai->DescribeState());
        return true;
    }

    bool HandleInfo(ChatHandler* handler)
    {
        return StockadeTest::ShowBossInfo(handler, NPC_KAM, BOSS_KAM);
    }

    bool HandleState(ChatHandler* handler)
    {
        boss_kam_deepfury_rework* ai = KamAI(handler);
        if (!ai)
            return false;
        handler->PSendSysMessage("kam: {}", ai->DescribeState());
        return true;
    }

    bool HandleLight(ChatHandler* handler) { return Fire(handler, ACTION_TEST_LIGHT, "light"); }
    bool HandleLightAll(ChatHandler* handler) { return Fire(handler, ACTION_TEST_LIGHT_ALL, "lightall"); }
    bool HandleBombs(ChatHandler* handler) { return Fire(handler, ACTION_TEST_BOMBS, "bombs"); }
    bool HandleTrailBomb(ChatHandler* handler) { return Fire(handler, ACTION_TEST_TRAIL_BOMB, "trailbomb"); }
    bool HandleBlow(ChatHandler* handler) { return Fire(handler, ACTION_TEST_BLOW, "blow"); }
    bool HandleShield(ChatHandler* handler) { return Fire(handler, ACTION_TEST_SHIELD, "shield"); }
    bool HandleSlam(ChatHandler* handler) { return Fire(handler, ACTION_TEST_SLAM, "slam"); }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info",      HandleInfo,      SEC_GAMEMASTER, Console::No },
            { "state",     HandleState,     SEC_GAMEMASTER, Console::No },
            { "light",     HandleLight,     SEC_GAMEMASTER, Console::No },
            { "lightall",  HandleLightAll,  SEC_GAMEMASTER, Console::No },
            { "bombs",     HandleBombs,     SEC_GAMEMASTER, Console::No },
            { "trailbomb", HandleTrailBomb, SEC_GAMEMASTER, Console::No },
            { "blow",      HandleBlow,      SEC_GAMEMASTER, Console::No },
            { "shield",    HandleShield,    SEC_GAMEMASTER, Console::No },
            { "slam",      HandleSlam,      SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_kam_deepfury_rework()
{
    RegisterDungeonReworkCreatureAI(boss_kam_deepfury_rework, StockadeRework::kInstanceScriptName);
    StockadeTest::RegisterBoss("kam", TestCommands());
}
