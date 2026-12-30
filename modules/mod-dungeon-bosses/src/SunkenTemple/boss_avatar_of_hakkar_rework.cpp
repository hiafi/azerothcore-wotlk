/*
 * mod-dungeon-bosses, Sunken Temple D5: the Avatar of Hakkar (8443), The Blood God. Build spec
 * docs/dungeons/sunken-temple-rework.md (S:1118-1303), handoff section 3.5 D5 digest; the pure half (numbers, rules) is
 * AvatarOfHakkarLogic.h, the data apps/dbc-tools source/npcs/sunken_temple/avatar_of_hakkar.py, the texts, the start
 * object and the stock event's removal the SQL rev rev_avatar_of_hakkar_sunken_temple.sql.
 *
 *   slot      SLOT_AVATAR (7); ScriptName boss_avatar_of_hakkar_rework (bound by avatar_of_hakkar.py)
 *   numbers   SunkenTempleRework::Health::kAvatar (section 3.6; HealthModifier::kAvatar); Bloodkeepers kBloodkeeper
 *   spells    kSpellsAvatar 223960-224059; creatures 302150-302159; GOs 301620-301622
 *   notes     summoned, never spawned: the start object (go_sunk_avatar_focus, 301620 at the focus) replaces the stock
 *             egg path; the instance tracks him by guid (GetGuidData(kGuidBossBase + SLOT_AVATAR)); his room is
 *             AvatarArena; immunity -325 kept (no kick)
 *
 * The start: any player uses the object at the focus (out of combat, slot 7 neither fighting nor DONE). The Shade of
 * Hakkar (stock 8440, a look) stands at the focus, both doors close, and 5 s later he is summoned there with his stock
 * yell and engages every player in the room. A wipe (or nobody left in the room) opens the doors, despawns him and
 * resets the object; his death opens the doors and leaves the object used (cold restart: the object reads slot 7).
 *
 * The fight (the boss's clock _fightMs; a 20 s cycle from the pull):
 *   3 s       Corrupted Blood on 2 (heroic 3) random players, the tank included, an emote naming them: 4% (heroic 5%)
 *             every 2 s; at each tick it jumps to every clean player within 5 (heroic 8) yd of a carrier (the first
 *             carrier keeps it; a carrier already drunk, waiting 1 s for its cure, passes nothing on: R-1 GB m1); it
 *             lasts until he drinks it. Bots: a Spread on the carriers (tag 1490).
 *   8, 16 s   Blood Nova: 15% (heroic 20%) to everyone (tag 1496).
 *   17 s      Drain Blood: a 3 s bar (not kickable) and the emote; a 90 degree 20 yd cone on his facing (the tank). The
 *             Frontal (tag 1491, carriers excluded, the tank exempt) hits a clean player who is not the tank for 40%
 *             (heroic 50%), Weakened, and heals him 1% (heroic 3%). As the bar lands the tank and every carrier in the
 *             cone are drunk (tag 1497): 20% (heroic 30%); a clean tank heals him 1% (3%), a carrier hurts him 1% and
 *             is cured 1 s later (after the Frontal's resolve). Everyone drunk cannot be healed for 5 s. The carriers'
 *             cone Soak (tag 1492, eligibility the carriers, ClaimWindow) sends the bots in. The bot tank plants its
 *             feet for the bar (a Spot where it stands, tag 1500) and leaves the plague's Spread until the cure, or the
 *             carriers running in would push it off and swing the cone away from them.
 *   10 s, +30 Hakkari Bloodkeepers (302150, 12,000 / 20,000): one on normal (its side alternates north
 *             then south), one a side on heroic, rising 3 yd from the focus (user 2026-12-30); each walks at 2.7 yd/s
 *             (about 15 s) to its side's nearest unfed flame (heroic: no cap, the least-fed) and feeds it: he heals 5%
 *             and deals 10% more for the fight (a visible stack). Normal four at most. Ranged kill them first (target
 *             priority). Tag 1493 (a log line live).
 *   Fed bonus decision 59: normal grows his melee, the plague and Blood Nova; heroic grows every avoidable hit
 *             (BuffedPct, rule 148; ceiling 20 feedings, logged, RB-121).
 *   Heroic    the first feeding returns Curse of Tongues (1 s of each cycle, every player within 20 yd, casting 50%
 *             slower 15 s, a Curse: the bots' dispel), the second Lash (11 s: 1 s stun and 5 s disarm on the tank), the
 *             third Cause Insanity (5 s: a random player who is not the tank, hostile to friends 8 s, Magic; section 7
 *             #1 A: never in the bots' dispels or hostile auras), the fourth: Drain Blood cures nobody. Spat pools (one
 *             ZoneSet, tag 1494): 4 yd where each drunk carrier stood, 5 yd where a Bloodkeeper died; 20% a second and
 *             Corrupted Blood to whoever touches one. The tank turns the cone off the pools (frontalProtects, F77).
 *   Bots      Spread, Soak (carriers), Zone (the Frontal, the pools), target priority (Bloodkeepers), dispel (Tongues).
 */

#include "ArenaGuard.h"
#include "AvatarOfHakkarLogic.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Containers.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitBarLatch.h"
#include "DungeonKitFields.h"
#include "GameObject.h"
#include "GameObjectAI.h"
#include "InstanceScript.h"
#include "Map.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "Random.h"
#include "ScriptedCreature.h"
#include "SpellAuras.h"
#include "StringFormat.h"
#include "SunkenTempleRework.h"
#include "SunkenTempleShared.h"
#include "SunkenTempleTestCommand.h"
#include "TemporarySummon.h"
#include <array>
#include <cmath>
#include <list>
#include <map>
#include <string>
#include <unordered_map>
#include <vector>

using namespace Acore::ChatCommands;
using namespace SunkenTempleRework;
using namespace AvatarOfHakkar;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;
using DungeonKit::IsHeroicMap;
using AvatarOfHakkar::kKey;

namespace
{
    Milliseconds Ms(uint64 ms)
    {
        return Milliseconds(ms);
    }

    // Drain Blood must land (rule 86: the kit's latch; not kickable, so no kick reward and no lockout).
    constexpr DungeonKit::BarSpec kDrainBar{ .spell = SPELL_AV_DRAIN_BAR, .tag = TAG_AV_DRAIN_BAR, .name = "drain" };

    uint8 constexpr kSchoolShadow = SPELL_SCHOOL_SHADOW;
    float constexpr kEmoteRangeYd = 120.f;      // the room and its door alcoves
    float constexpr kEventSearchYd = 120.f;     // the doors, the object and the Shade from anything in the room

    // The Bloodkeeper's AI hooks.
    uint32 constexpr kDataFlame = 1;            // SetData(kDataFlame, flame): walk to kAvatarFlames[flame]
    int32 constexpr kActionArrived = 1;
    int32 constexpr kActionStuck = 2;
    int32 constexpr kGuidKeeperArrived = 1;     // the boss's SetGUID: this Bloodkeeper reached its flame

    bool CountsAsPlayer(Player const* player)
    {
        return player && player->IsInWorld() && player->IsAlive() && !player->IsGameMaster();
    }

    // In the fight: on his floor within 60 yd of the focus (the room and its door alcoves). Every random pick, hit and
    // jump uses this, so a player left outside the doors is never picked (LS B14).
    bool InRoom(WorldObject const* o)
    {
        return o->GetExactDist2d(kAvatarFocus.x, kAvatarFocus.y) <= Tune::kFightRadiusYd
            && std::fabs(o->GetPositionZ() - kAvatarFocus.z) <= Tune::kFightZBandYd;
    }

    std::vector<Player*> RoomPlayers(WorldObject const* ref)
    {
        std::vector<Player*> out;
        if (!ref || !ref->IsInWorld())
            return out;
        for (auto const& itr : ref->GetMap()->GetPlayers())
            if (Player* p = itr.GetSource())
                if (CountsAsPlayer(p) && InRoom(p))
                    out.push_back(p);
        return out;
    }

    bool IsCarrier(Unit const* u)
    {
        return u && u->HasAura(SPELL_AV_CORRUPTED_BLOOD);
    }

    void LogEvent(char const* what, std::string const& detail)
    {
        DungeonKit::LogMechanic(kLogDungeon, kKey, what, detail);
    }

    // Both doors (stock 149432 south, 149433 north; found by entry, rule 18). Their spawns stand open (the rev's state
    // 0, GO_STATE_ACTIVE); READY closes them (the stock SmartAI's own values).
    void SetDoors(WorldObject* ref, bool open)
    {
        for (uint32 entry : kDoors)
        {
            std::list<GameObject*> doors;
            ref->GetGameObjectListWithEntryInGrid(doors, entry, kEventSearchYd);
            for (GameObject* door : doors)
                door->SetGoState(open ? GO_STATE_ACTIVE : GO_STATE_READY);
        }
    }

    void DespawnShade(WorldObject* ref)
    {
        std::list<Creature*> shades;
        ref->GetCreatureListWithEntryInGrid(shades, NPC_SHADE_OF_HAKKAR, kEventSearchYd);
        for (Creature* shade : shades)
            shade->DespawnOrUnsummon();
    }

    // The start object reads slot 7 (its AI's Reset): used while DONE, ready otherwise.
    void RefreshFocus(WorldObject* ref)
    {
        if (GameObject* focus = ref->FindNearestGameObject(GO_AV_FOCUS, kEventSearchYd))
            if (focus->AI())
                focus->AI()->Reset();
    }

    // A wipe, an empty room or a failed summon: the doors open, the Shade goes, the object is ready again.
    void ResetEvent(WorldObject* ref, char const* why)
    {
        if (!ref || !ref->IsInWorld())
            return;
        SetDoors(ref, true);
        DespawnShade(ref);
        RefreshFocus(ref);
        LogEvent("event-reset", Acore::StringFormat("why={}", why));
    }

    // His death: the doors open; the object stays used (slot 7 DONE).
    void EventDone(WorldObject* ref)
    {
        if (!ref || !ref->IsInWorld())
            return;
        SetDoors(ref, true);
        DespawnShade(ref);
        RefreshFocus(ref);
        LogEvent("event-done", "doors open");
    }
}

struct boss_avatar_of_hakkar_rework : public BossAI
{
    explicit boss_avatar_of_hakkar_rework(Creature* creature)
        : BossAI(creature, SLOT_AVATAR), _arena(ArenaFor(SLOT_AVATAR), LeashOptions(kKey))
    {
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Encounter
    // ----------------------------------------------------------------------------------------------------------------
    void Reset() override
    {
        _Reset();
        Cleanup();
        if (me->IsAlive())
            me->SetFullHealth();    // rule 47 (RB-71)
    }

    // The start object summons him 5 s after its use: the stock yell, then every player in the room.
    void IsSummonedBy(WorldObject* /*summoner*/) override
    {
        me->SetHomePosition(me->GetPosition());
        Talk(YELL_AV_AGGRO);
        uint32 engaged = 0;
        for (Player* p : RoomPlayers(me))
        {
            me->EngageWithTarget(p);
            ++engaged;
        }
        LogFiring(me, kKey, "summoned", 0, Acore::StringFormat("players={}", engaged));
        if (!engaged)
        {
            ResetEvent(me, "nobody-in-room");
            me->DespawnOrUnsummon(Ms(1000));
        }
    }

    void JustEngagedWith(Unit* who) override
    {
        BossAI::JustEngagedWith(who);
        if (!me->IsEngaged())
            return;     // BossAI evaded

        Cleanup();      // a `.dbtest` firing out of combat may have left something behind
        _fightMs = 0;
        _heroic = IsHeroicMap(me);
        _engaged = true;
        _plagueDue = Tune::kPlagueEveryMs;
        _keeperDue = Tune::kKeeperFirstMs;
        BossMechanics::EncounterOptions options;
        options.bossStateId = SLOT_AVATAR;
        Mechanic::BeginEncounter(me, options);
        _arena.Engage(me);
        OnBossPull(me, kKey);
        Describe();
    }

    void EnterEvadeMode(EvadeReason why) override
    {
        Summary("wipe");
        Cleanup();
        BossAI::EnterEvadeMode(why);
        if (me->IsAlive())
            me->SetFullHealth();    // rule 47 (RB-71)
        ResetEvent(me, "wipe");     // slot 7 is NOT_STARTED again (BossAI): the object is ready
        me->DespawnOrUnsummon(Ms(1000));
    }

    void JustDied(Unit* killer) override
    {
        LogFiring(me, kKey, "death", uint32(_fightMs), Acore::StringFormat("killer={} feeds={} drains={}",
            killer ? killer->GetName() : "none", _feeds, _drains));
        Summary("kill");
        _bars.Reset();
        Cleanup();
        BossAI::JustDied(killer);
        EventDone(me);
        FillEggs();
    }

    // WP Q: his death fills the Egg of Hakkar of every holder of The God Hakkar on the map (AvatarOfHakkarLogic.h
    // Egg; normal and heroic; SunkenTempleShared FillEgg). A holder off the map now (released to the graveyard) is
    // filled when he comes back in (the instance's OnPlayerEnter catch-up, F-Q).
    void FillEggs()
    {
        uint32 filled = 0;
        for (MapReference const& ref : me->GetMap()->GetPlayers())
            if (FillEgg(ref.GetSource()))
                ++filled;
        if (filled)
            LogFiring(me, kKey, "egg-filled", uint32(_fightMs), Acore::StringFormat("players={}", filled));
    }

    // Only the Bloodkeepers join his fight; the pool looks live in _poolLooks (Cleanup despawns them), never zoned.
    void JustSummoned(Creature* summon) override
    {
        if (summon && JoinsHisFight(summon->GetEntry()))
            BossAI::JustSummoned(summon);
    }

    void SummonedCreatureDies(Creature* summon, Unit* killer) override
    {
        if (summon && summon->GetEntry() == NPC_AV_BLOODKEEPER)
            KeeperDied(summon, killer);
    }

    void SetGUID(ObjectGuid const& guid, int32 id) override
    {
        if (id == kGuidKeeperArrived)
            Feed(guid);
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

    void UpdateAI(uint32 diff) override
    {
        SunkenTempleRework::NoAssist(me);   // rule 29, LESSONS L1: every tick, before UpdateVictim
        if (!UpdateVictim())
            return;
        uint64 const prev = _fightMs;
        _fightMs += diff;
        if (!_arena.Update(me, diff))
            return;     // off the arena, or nobody on it for 10 s: evading

        if (auto r = _bars.Check(me))     // every tick, before any gate (rule 86, W14)
            OnBarEnded(*r);
        if (_cureAt && _fightMs >= _cureAt)
            Cure();
        if (_carriersChanged)
        {
            _carriersChanged = false;   // a spat pool infected someone (OnPoolHit): the bots see the new carrier now
            RefreshSpread();
            Describe();
        }
        if (_fightMs >= _plagueDue)
        {
            _plagueDue += Tune::kPlagueEveryMs;
            PlagueTick();
        }
        if (_fightMs >= _keeperDue)
        {
            _keeperDue += Tune::kKeeperEveryMs;
            SendKeepers();
        }
        for (Beat beat : BeatsDue(prev, _fightMs))
            FireBeat(beat);
        if (_drainRetryAt && _fightMs >= _drainRetryAt)
        {
            _drainRetryAt = 0;
            StartDrain();
        }
        if (_bars.Busy(me))
            return;     // he stands for the Drain Blood bar
        DoMeleeAttackIfReady();
    }

    // ----------------------------------------------------------------------------------------------------------------
    // `.dbtest sunk avatar` entry points
    // ----------------------------------------------------------------------------------------------------------------
    enum class TestMechanic : uint8
    {
        Corrupt,
        Nova,
        Drain,
        Keeper,
        Feed,
        Pool,
    };

    // Empty: fired. Otherwise the reason it was not.
    std::string TestFire(TestMechanic mechanic, Player* gm)
    {
        if (!me->IsAlive())
            return "The Avatar of Hakkar is dead.";
        if (!me->IsEngaged())
            return "Pull him first (use the object at the focus): the fight's clock and its players.";
        switch (mechanic)
        {
            case TestMechanic::Corrupt:
                Corrupt();
                return {};
            case TestMechanic::Nova:
                Nova();
                return {};
            case TestMechanic::Drain:
                if (_bars.Busy(me))
                    return "The Drain Blood bar is casting.";
                StartDrain();
                return {};
            case TestMechanic::Keeper:
                SendKeepers();
                return {};
            case TestMechanic::Feed:
            {
                std::optional<uint32> const flame = PickFlame(kAvatarFocus.XY(), FlameStates(), _heroic);
                if (!flame)
                    return "No flame left to feed (normal: four at most).";
                FeedFlame(*flame, nullptr);
                return {};
            }
            case TestMechanic::Pool:
                if (!gm)
                    return "No player to drop the pool on.";
                AddPool(gm->GetPosition(), Tune::kSpatPoolYd, "test");
                return {};
            default:
                return "Unknown mechanic.";
        }
    }

    std::string TestState() const
    {
        return Acore::StringFormat("{} fight={}s cycle={}s feeds={} (counted {}, bonus {:.0f}%) flames={}/{}/{}/{} "
            "keepers walking={} carriers={} pools={} cure={}; drains={} drunk carriers={} drunk clean={} "
            "jumps={} novas={} keepers sent={} killed={} fed={}", _heroic ? "heroic" : "normal", _fightMs / 1000,
            (_fightMs % Tune::kCycleMs) / 1000, _feeds, CountedFeeds(_feeds, _heroic), FedBonusPct(_feeds, _heroic),
            _flameFeeds[0], _flameFeeds[1], _flameFeeds[2], _flameFeeds[3], _keeperFlame.size(), CarrierCount(),
            _poolSpots.size(), DrinkCures(_feeds, _heroic) ? "yes" : "no", _drains, _carriersDrunk, _cleanDrunk,
            _jumps, _novas, _keepersSent, _keepersKilled, _keepersFed);
    }

    bool HeroicNumbers() const { return IsHeroicMap(me); }

    // The Frontal's onHit (the registry, capture guids only): a clean player drunk heals him.
    static void OnCleanDrunkHit(ObjectGuid owner, Unit* hit)
    {
        Player* p = hit ? hit->ToPlayer() : nullptr;
        Creature* boss = p ? ObjectAccessor::GetCreature(*p, owner) : nullptr;
        auto* ai = (boss && boss->IsAIEnabled) ? dynamic_cast<boss_avatar_of_hakkar_rework*>(boss->AI()) : nullptr;
        if (ai)
            ai->CleanDrunk(p);
    }

    // The pools' onHit: whoever touches one carries Corrupted Blood. The bots' Spread and frontalAims catch up on his
    // next tick (R-1 GB N-1; never re-registered inside the resolve that runs this callback).
    static void OnPoolHit(ObjectGuid owner, Unit* hit)
    {
        Player* p = hit ? hit->ToPlayer() : nullptr;
        Creature* boss = p ? ObjectAccessor::GetCreature(*p, owner) : nullptr;
        if (!boss || !boss->IsAlive() || !p->IsAlive() || IsCarrier(p))
            return;
        boss->AddAura(SPELL_AV_CORRUPTED_BLOOD, p);
        auto* ai = boss->IsAIEnabled ? dynamic_cast<boss_avatar_of_hakkar_rework*>(boss->AI()) : nullptr;
        if (ai)
            ai->_carriersChanged = true;
    }

private:
    struct PoolSpot
    {
        Position at;
        float radius = 0.f;
    };

    // ----------------------------------------------------------------------------------------------------------------
    // The cycle
    // ----------------------------------------------------------------------------------------------------------------
    void FireBeat(Beat beat)
    {
        if (!BeatUnlocked(beat, _feeds, _heroic))
            return;
        switch (beat)
        {
            case Beat::Tongues:
                Tongues();
                break;
            case Beat::Corrupt:
                Corrupt();
                break;
            case Beat::Insanity:
                Insanity();
                break;
            case Beat::Nova:
                Nova();
                break;
            case Beat::Lash:
                Lash();
                break;
            case Beat::Drain:
                StartDrain();
                break;
        }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Corrupted Blood
    // ----------------------------------------------------------------------------------------------------------------
    void Corrupt()
    {
        std::vector<Player*> clean;
        for (Player* p : RoomPlayers(me))
            if (!IsCarrier(p))
                clean.push_back(p);
        uint32 const n = CarriersToPick(uint32(clean.size()), _heroic);
        Acore::Containers::RandomResize(clean, n);
        std::vector<std::string> names;
        for (Player* p : clean)
        {
            me->AddAura(SPELL_AV_CORRUPTED_BLOOD, p);
            names.push_back(p->GetName());
        }
        _infected += uint32(clean.size());
        if (!names.empty())
            me->Talk(CarrierEmote(names), CHAT_MSG_RAID_BOSS_EMOTE, LANG_UNIVERSAL, kEmoteRangeYd, nullptr);
        RefreshSpread();
        Describe();
        if (_heroic && !names.empty())
            Log("aim", Acore::StringFormat("frontalAims at {} carriers (the tank's quarter turn) tag={}",
                CarrierCount(), uint32(TAG_AV_AIM)));
        Log("corrupt", Acore::StringFormat("picked={} carriers={} jump={:.0f}yd tag={}", clean.size(),
            CarrierCount(), Tune::kJumpYd(_heroic), uint32(TAG_AV_PLAGUE)));
    }

    // Every 2 s: the plague jumps from each carrier to every clean player in reach (the newly caught tick from the next
    // beat), then hits every carrier. A carrier the drink took (in _toCure, cured 1 s after the bar) still takes its
    // tick but passes nothing on (R-1 GB m1, PlagueJumps).
    void PlagueTick()
    {
        std::vector<Player*> const players = RoomPlayers(me);
        std::vector<Player*> carriers;
        std::vector<PlagueBody> bodies;
        bodies.reserve(players.size());
        for (Player* p : players)
        {
            bool const carrier = IsCarrier(p);
            if (carrier)
                carriers.push_back(p);
            bodies.push_back({ DungeonKit::PlaneOf(p), p->GetPositionZ(), carrier, _toCure.count(p->GetGUID()) > 0 });
        }
        if (carriers.empty())
        {
            RefreshSpread();
            return;
        }
        uint32 caught = 0;
        for (std::size_t q : PlagueJumps(bodies, _heroic))
        {
            me->AddAura(SPELL_AV_CORRUPTED_BLOOD, players[q]);
            ++caught;
        }
        float const pct = HitPct(Hit::Plague, _feeds, _heroic);
        for (Player* c : carriers)
        {
            int32 const amount = int32(DungeonKit::RefFlatOn(me, c, pct));
            if (amount > 0)
                me->CastCustomSpell(c, SPELL_AV_CORRUPTED_TICK, &amount, nullptr, nullptr, true);
        }
        ++_plagueTicks;
        if (caught)
        {
            _jumps += caught;
            Describe();
            Log("jump", Acore::StringFormat("caught={} carriers={} tag={}", caught, carriers.size() + caught,
                uint32(TAG_AV_PLAGUE_TICK)));
        }
        RefreshSpread();
    }

    // The bots' Spread on every carrier (the aura keys the carriers, the Aggem pattern), re-registered each tick.
    // Contagion (CLEAR2, STAGE-CLEAR2-DIAG-AVATAR-REPORT): the plague only jumps to clean players, so a carrier does
    // not hold its spot while it carries (it chases and kills the Bloodkeepers) and carriers ignore each other's
    // circles (they share the Drain cone).
    // While Drain Blood runs (to the cure) the planted tank is not eligible: it neither backs off from the carriers
    // running into the cone nor keeps them off itself. The jump rule (PlagueJumps) does not change.
    void RefreshSpread()
    {
        if (_spread)
            Mechanic::Cancel(me, _spread);
        _spread = MechanicHandle();
        if (!CarrierCount())
            return;
        BossMechanics::Eligibility eligible;
        if (!_planted.IsEmpty())
        {
            for (Player* p : RoomPlayers(me))
                if (p->GetGUID() != _planted)
                    eligible.carriers.insert(p->GetGUID());
            if (eligible.carriers.empty())      // an empty list means everyone
                return;
        }
        MechanicRef ref = Mechanic::Spread(me, Tune::kJumpYd(_heroic), Ms(Tune::kSpreadWarnMs));
        if (!ref.IsValid())
            return;
        if (!_planted.IsEmpty())
            ref.Eligible(eligible);
        ref.SelfTrigger(SPELL_AV_CORRUPTED_BLOOD, 1).Contagion().NoTelegraph().Within(FloorBounds(SLOT_AVATAR))
            .Tag(TAG_AV_PLAGUE);
        _spread = ref.Handle();
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Blood Nova
    // ----------------------------------------------------------------------------------------------------------------
    void Nova()
    {
        DoCastSelf(SPELL_AV_BLOOD_NOVA_LOOK, true);
        GuidSet all;
        for (Player* p : RoomPlayers(me))
            all.insert(p->GetGUID());
        float const pct = HitPct(Hit::Nova, _feeds, _heroic);
        if (!all.empty())
        {
            DungeonKit::RegistryHitSpec spec;
            spec.pct = pct;
            spec.tankPct = pct;
            spec.school = kSchoolShadow;
            spec.spellId = SPELL_AV_BLOOD_NOVA;
            spec.weakened = false;
            spec.tag = TAG_AV_NOVA;
            DungeonKit::RegistryHit(me, all, spec);
        }
        ++_novas;
        Log("nova", Acore::StringFormat("hit={} pct={:.1f} tag={}", all.size(), pct, uint32(TAG_AV_NOVA)));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Drain Blood
    // ----------------------------------------------------------------------------------------------------------------
    void StartDrain()
    {
        DungeonKit::BarStart const start = _bars.Start(me, nullptr, kDrainBar);
        if (start != DungeonKit::BarStart::Started)
        {
            _drainRetryAt = _fightMs + DungeonKit::BarLatch::RetryMs(kDrainBar);
            return;
        }
        ++_drains;
        Talk(EMOTE_AV_DRAIN);
        RegisterDrain();
    }

    // The Frontal for the clean (the tank exempt; carriers excluded) and the carriers' cone Soak, both resolving as the
    // bar lands. The tank holds his facing through the cast (HoldTankFacing) so the carriers can walk in.
    void RegisterDrain()
    {
        ClearDrain();
        float const clean = HitPct(Hit::CleanDrink, _feeds, _heroic);
        BossMechanics::Eligibility notCarriers;
        notCarriers.excludeAuras = { SPELL_AV_CORRUPTED_BLOOD };
        notCarriers.playersOnly = true;
        ObjectGuid const owner = me->GetGUID();
        MechanicRef frontal = Mechanic::Cone(me, me, Tune::kConeDeg, Tune::kConeLengthYd, Ms(Tune::kDrainCastMs),
            BossMechanics::TankExempt::Yes);
        if (frontal.IsValid())
        {
            frontal.Damage(clean).TankDamage(clean).School(kSchoolShadow).Spell(SPELL_AV_DRAIN_BLOOD)
                .Rider(SPELL_AV_DRAINED).Weakened().Eligible(notCarriers).HoldTankFacing()
                .Within(FloorBounds(SLOT_AVATAR)).Color(BossMechanics::Color::Green).Tag(TAG_AV_DRAIN)
                .OnHit([owner](Unit* hit) { OnCleanDrunkHit(owner, hit); });
            _frontal = frontal.Handle();
        }
        uint32 const carriers = CarrierCount();
        bool const cures = DrinkCures(_feeds, _heroic);
        if (carriers && cures)
        {
            BossMechanics::Eligibility carriersOnly;
            carriersOnly.auraSpell = SPELL_AV_CORRUPTED_BLOOD;
            carriersOnly.minStacks = 1;
            carriersOnly.playersOnly = true;
            MechanicRef soak = Mechanic::Soak(me, BossMechanics::Shapes::Cone(BossMechanics::Anchor(me),
                Tune::kConeDeg, Tune::kConeLengthYd), uint8(std::min<uint32>(carriers, 255)),
                Ms(Tune::kDrainCastMs));
            if (soak.IsValid())
            {
                soak.Eligible(carriersOnly).ClaimWindow(Ms(Tune::kSoakLeadMs), Ms(Tune::kSoakStayMs))
                    .Within(FloorBounds(SLOT_AVATAR)).Color(BossMechanics::Color::Green).Tag(TAG_AV_DRAIN_SOAK);
                _soak = soak.Handle();
            }
        }
        PlantTank();
        Log("drain", Acore::StringFormat("n={} carriers={} soak={} hold={} cures={} clean-pct={:.1f} drink-pct={:.1f} "
            "tags={}/{}", _drains, carriers, _soak ? 1 : 0, _tankHold ? 1 : 0, cures ? "yes" : "no", clean,
            HitPct(Hit::Drink, _feeds, _heroic), uint32(TAG_AV_DRAIN), uint32(TAG_AV_DRAIN_SOAK)));
    }

    // The tank holds the spot it stands on until the bar lands, so the cone stays still for the carriers.
    void PlantTank()
    {
        Unit* victim = me->GetVictim();
        Player* tank = victim ? victim->ToPlayer() : nullptr;
        if (!tank)
            return;
        std::unordered_map<ObjectGuid, Position> spots;
        spots[tank->GetGUID()] = tank->GetPosition();
        MechanicRef ref = Mechanic::Spot(me, spots, Ms(Tune::kDrainCastMs), Tune::kTankHoldYd);
        if (!ref.IsValid())
            return;
        ref.HoldTankFacing().NoTelegraph().Within(FloorBounds(SLOT_AVATAR)).Tag(TAG_AV_TANK_HOLD);
        _tankHold = ref.Handle();
        _planted = tank->GetGUID();
        RefreshSpread();
    }

    // The tank is back in the plague's Spread.
    void ReleaseTank()
    {
        if (_planted.IsEmpty())
            return;
        _planted = ObjectGuid::Empty;
        RefreshSpread();
    }

    // An interrupted or lost bar ends its markers (rule 13); a landed one leaves them to resolve on their own timer.
    void ClearDrain()
    {
        _planted = ObjectGuid::Empty;
        for (MechanicHandle* h : { &_frontal, &_soak, &_tankHold })
        {
            if (*h)
                Mechanic::Cancel(me, *h);
            *h = MechanicHandle();
        }
    }

    void OnBarEnded(DungeonKit::BarResult const& r)
    {
        // A bar that ends on the killing tick never lands (CLEAR3: a heroic drink hit a player after the kill, spat a
        // pool after Cleanup() and restarted the hp-trace on the corpse).
        if (r.tag != TAG_AV_DRAIN_BAR || !me->IsAlive())
            return;
        if (r.Landed())
        {
            LandDrain();
            return;
        }
        ClearDrain();
        RefreshSpread();
        me->StopMoving();
        if (r.retryMs)
            _drainRetryAt = _fightMs + r.retryMs;
        Log("drain-lost", Acore::StringFormat("end={} retry={}ms", uint32(r.end), r.retryMs));
    }

    // The bar landed: the tank and every carrier in the cone are drunk (the clean non-tank are the Frontal's).
    void LandDrain()
    {
        _frontal = MechanicHandle();    // both resolve at their own timer
        _soak = MechanicHandle();
        _tankHold = MechanicHandle();
        Unit const* victim = me->GetVictim();
        Vec2 const at = DungeonKit::PlaneOf(me);
        float const facing = me->GetOrientation();
        bool const cures = DrinkCures(_feeds, _heroic);
        GuidSet drunk;
        std::vector<Player*> carriers;
        uint32 missed = 0;
        for (Player* p : RoomPlayers(me))
        {
            bool const tank = p == victim;
            bool const carrier = IsCarrier(p);
            if (!tank && !carrier)
                continue;
            bool const inside = DungeonKit::InFrontalCone(at, facing, DungeonKit::PlaneOf(p), Tune::kConeDeg,
                Tune::kConeLengthYd, p->GetCombatReach())
                && std::fabs(p->GetPositionZ() - me->GetPositionZ()) <= Tune::kJumpZYd;
            if (!inside)
            {
                missed += carrier ? 1 : 0;
                continue;
            }
            drunk.insert(p->GetGUID());
            DrainLine(p);
            if (carrier)
                carriers.push_back(p);
            else
                HealHim(DrinkFor(true, false, _feeds, _heroic).healsHimPct, SPELL_AV_CLEAN_BLOOD);
        }
        float const pct = HitPct(Hit::Drink, _feeds, _heroic);
        if (!drunk.empty())
        {
            DungeonKit::RegistryHitSpec spec;
            spec.pct = pct;
            spec.tankPct = pct;
            spec.school = kSchoolShadow;
            spec.spellId = SPELL_AV_DRAIN_BLOOD;
            spec.weakened = false;
            spec.rider = SPELL_AV_DRAINED;
            spec.tag = TAG_AV_DRINK;
            DungeonKit::RegistryHit(me, drunk, spec);
        }
        for (Player* c : carriers)
        {
            Drink const d = DrinkFor(c == victim, true, _feeds, _heroic);
            int32 const hurt = int32(me->CountPctFromMaxHealth(d.hurtsHimPct));
            if (hurt > 0)
                c->CastCustomSpell(me, SPELL_AV_TAINTED_BLOOD, &hurt, nullptr, nullptr, true);
            if (_heroic)
                AddPool(c->GetPosition(), Tune::kSpatPoolYd, "spat");
            if (d.cures)
                _toCure.insert(c->GetGUID());
        }
        _carriersDrunk += uint32(carriers.size());
        if (victim && drunk.count(victim->GetGUID()) && !IsCarrier(victim))
            ++_cleanDrunk;
        if (!_toCure.empty())
            _cureAt = _fightMs + Tune::kCureDelayMs;
        else
            ReleaseTank();
        Log("drink", Acore::StringFormat("drunk={} carriers={} missed-carriers={} pct={:.1f} cures={} tag={}",
            drunk.size(), carriers.size(), missed, pct, cures ? "yes" : "no", uint32(TAG_AV_DRINK)));
    }

    // The look of the drink: a stalker at his jaws channels a line at the player (one stalker each).
    void DrainLine(Player* p)
    {
        Position at = me->GetPosition();
        at.m_positionZ += Tune::kDrainLineUpYd;
        Creature* s = me->SummonCreature(NPC_AV_DRAIN_LINE, at, TEMPSUMMON_TIMED_DESPAWN, Tune::kDrainLineMs + 500);
        if (!s)
            return;
        s->SetReactState(REACT_PASSIVE);
        s->SetDisableGravity(true);
        s->CastSpell(p, SPELL_AV_DRAIN_LINE, true);
    }

    // A clean player hit by the Frontal (the registry's onHit) heals him 1% (heroic 3%).
    void CleanDrunk(Player* p)
    {
        if (!p || !me->IsAlive())
            return;
        ++_cleanDrunk;
        DrainLine(p);
        HealHim(DrinkFor(false, false, _feeds, _heroic).healsHimPct, SPELL_AV_CLEAN_BLOOD);
    }

    // 1 s after the bar (the Frontal has resolved, so a cured carrier is never drunk twice): the drunk carriers lose
    // Corrupted Blood.
    void Cure()
    {
        _cureAt = 0;
        uint32 cured = 0;
        for (ObjectGuid const& guid : _toCure)
            if (Player* p = ObjectAccessor::GetPlayer(*me, guid))
                if (IsCarrier(p))
                {
                    p->RemoveAurasDueToSpell(SPELL_AV_CORRUPTED_BLOOD);
                    ++cured;
                }
        _toCure.clear();
        _cured += cured;
        _planted = ObjectGuid::Empty;
        RefreshSpread();
        Describe();
        Log("cure", Acore::StringFormat("cured={} carriers={}", cured, CarrierCount()));
    }

    void HealHim(float pct, uint32 spell)
    {
        int32 const amount = int32(me->CountPctFromMaxHealth(pct));
        if (amount > 0 && me->IsAlive())
            me->CastCustomSpell(me, spell, &amount, nullptr, nullptr, true);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Hakkari Bloodkeepers and the fed flames
    // ----------------------------------------------------------------------------------------------------------------
    std::array<FlameState, Tune::kFlames> FlameStates() const
    {
        std::array<FlameState, Tune::kFlames> flames{};
        for (uint32 i = 0; i < Tune::kFlames; ++i)
            flames[i].feeds = _flameFeeds[i];
        for (auto const& [guid, flame] : _keeperFlame)
            if (flame < Tune::kFlames)
                flames[flame].reserved = true;
        return flames;
    }

    void SendKeepers()
    {
        uint32 const wave = _waves++;
        std::array<FlameState, Tune::kFlames> flames = FlameStates();
        for (Door door : WaveDoors(wave, _heroic))
        {
            Point3 const from = KeeperSpawn(door);     // the middle of the room
            std::optional<uint32> const flame = PickFlame(DoorPoint(door).XY(), flames, _heroic);
            if (!flame)
            {
                Log("keeper-none", Acore::StringFormat("wave={} door={} (every flame fed or taken)", wave,
                    door == Door::North ? "north" : "south"));
                continue;
            }
            flames[*flame].reserved = true;
            SummonKeeper(from, *flame, door);
        }
    }

    void SummonKeeper(Point3 const& from, uint32 flame, Door door)
    {
        float z = from.z;
        me->UpdateGroundPositionZ(from.x, from.y, z);
        float const facing = DungeonKit::BearingTo(from.XY(), kAvatarFlames[flame].XY());
        TempSummon* keeper = me->SummonCreature(NPC_AV_BLOODKEEPER, from.x, from.y, z, facing,
            TEMPSUMMON_CORPSE_TIMED_DESPAWN, Tune::kKeeperCorpseMs);
        if (!keeper)
        {
            Log("keeper-failed", Acore::StringFormat("flame={}", flame));
            return;
        }
        keeper->SetMaxHealth(Tune::kKeeperHealth(_heroic));
        keeper->SetFullHealth();
        _keeperFlame[keeper->GetGUID()] = flame;
        ++_keepersSent;
        if (keeper->IsAIEnabled)
        {
            keeper->AI()->SetData(kDataFlame, flame);
            keeper->AI()->Talk(EMOTE_AV_KEEPER);
        }
        Log("keeper", Acore::StringFormat("n={} door={} flame={} health={} walking={}", _keepersSent,
            door == Door::North ? "north" : "south", flame, Tune::kKeeperHealth(_heroic), _keeperFlame.size()));
    }

    // Killed on its way: its flame is free again; heroic, it spills a 5 yd pool where it fell.
    void KeeperDied(Creature* keeper, Unit* killer)
    {
        auto const it = _keeperFlame.find(keeper->GetGUID());
        if (it == _keeperFlame.end())
            return;
        _keeperFlame.erase(it);
        ++_keepersKilled;
        if (_heroic && me->IsEngaged())
            AddPool(keeper->GetPosition(), Tune::kKeeperPoolYd, "keeper");
        Log("keeper-killed", Acore::StringFormat("killed={} killer={} walking={}", _keepersKilled,
            killer ? killer->GetName() : "none", _keeperFlame.size()));
    }

    // A Bloodkeeper reached its flame (its AI's SetGUID).
    void Feed(ObjectGuid const& guid)
    {
        auto const it = _keeperFlame.find(guid);
        if (it == _keeperFlame.end())
            return;
        uint32 const flame = it->second;
        _keeperFlame.erase(it);
        Creature* keeper = ObjectAccessor::GetCreature(*me, guid);
        FeedFlame(flame, keeper);
    }

    void FeedFlame(uint32 flame, Creature* keeper)
    {
        if (flame >= Tune::kFlames || !me->IsAlive())
            return;
        ++_feeds;
        ++_flameFeeds[flame];
        if (keeper)
        {
            ++_keepersFed;
            keeper->SetUnitFlag(UNIT_FLAG_NOT_SELECTABLE | UNIT_FLAG_NON_ATTACKABLE);
            keeper->CastSpell(keeper, SPELL_AV_FEED_LOOK, true);
            keeper->DespawnOrUnsummon(Ms(Tune::kKeeperCorpseMs));
        }
        HealHim(Tune::kFeedHealPct, SPELL_AV_FEED_HEAL);
        uint32 const cap = _heroic ? Tune::kFeedCeilingHeroic : Tune::kFeedCapNormal;
        uint32 const stacks = DungeonKit::AddStacks(me, SPELL_AV_FED_FLAME, 1, me, cap);
        if (_feeds <= kFedYells)
            Talk(uint8(YELL_AV_FED_FIRST + _feeds - 1));
        if (CeilingBinds(_feeds, _heroic) && !_ceilingLogged)
        {
            _ceilingLogged = true;
            Log("feed-ceiling", Acore::StringFormat("feeds={} ceiling={} (heroic is uncapped by design; RB-121)",
                _feeds, Tune::kFeedCeilingHeroic));
        }
        if (_heroic)
            RebuildPools();     // the pools' hit grows with him (rule 148)
        Log("fed", Acore::StringFormat("feeds={} flame={} stacks={} bonus={:.0f}% cures={} tags={}/{}", _feeds,
            flame, stacks, FedBonusPct(_feeds, _heroic), DrinkCures(_feeds, _heroic) ? "yes" : "no",
            uint32(TAG_AV_KEEPER_FED), uint32(TAG_AV_NOVA)));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Heroic: the flames' spells and the spat pools
    // ----------------------------------------------------------------------------------------------------------------
    void Tongues()
    {
        uint32 hit = 0;
        for (Player* p : RoomPlayers(me))
            if (me->GetExactDist2d(p) <= Tune::kTonguesYd)
            {
                me->CastSpell(p, SPELL_AV_TONGUES, true);
                ++hit;
            }
        _tongues += hit;
        Log("tongues", Acore::StringFormat("hit={} within={:.0f}yd tag={}", hit, Tune::kTonguesYd,
            uint32(TAG_AV_NOVA)));
    }

    void Lash()
    {
        Unit* tank = me->GetVictim();
        if (!tank)
            return;
        me->CastSpell(tank, SPELL_AV_LASH_STUN, true);
        me->CastSpell(tank, SPELL_AV_LASH_DISARM, true);
        ++_lashes;
        Log("lash", Acore::StringFormat("on={} tag={}", tank->GetName(), uint32(TAG_AV_NOVA)));
    }

    // A random player who is not the tank (an insane tank would be his friend; a designer question).
    void Insanity()
    {
        Unit const* victim = me->GetVictim();
        std::vector<Player*> pool;
        for (Player* p : RoomPlayers(me))
            if (p != victim && !p->HasAura(SPELL_AV_CAUSE_INSANITY))
                pool.push_back(p);
        if (pool.empty())
            return;
        Player* target = Acore::Containers::SelectRandomContainerElement(pool);
        me->CastSpell(target, SPELL_AV_CAUSE_INSANITY, true);
        ++_insanities;
        Log("insanity", Acore::StringFormat("on={} for={}ms tag={}", target->GetName(), Tune::kInsanityMs,
            uint32(TAG_AV_NOVA)));
    }

    // Rule 154: every pool is a circle of ONE ZoneSet; its hit is fixed at registration, so a feeding rebuilds it.
    void MakePoolSet()
    {
        float const pct = HitPct(Hit::Pool, _feeds, _heroic);
        BossMechanics::Eligibility players;
        players.playersOnly = true;
        ObjectGuid const owner = me->GetGUID();
        MechanicRef ref = Mechanic::ZoneSet(me, BossMechanics::ZoneSets::Spec().Tick(Ms(Tune::kPoolTickMs)));
        if (!ref.IsValid())
            return;
        ref.Damage(pct).TankDamage(pct).School(kSchoolShadow).Spell(SPELL_AV_SPAT_POOL).Eligible(players)
            .Color(BossMechanics::Color::Green).Tag(TAG_AV_POOL).NoCross()
            .OnHit([owner](Unit* hit) { OnPoolHit(owner, hit); });
        _poolSet = ref.Handle();
        _poolSetPct = pct;
    }

    void RebuildPools()
    {
        if (!_poolSet)
            return;
        float const pct = HitPct(Hit::Pool, _feeds, _heroic);
        if (pct == _poolSetPct)
            return;
        Mechanic::Cancel(me, _poolSet);
        _poolSet = MechanicHandle();
        MakePoolSet();
        uint32 added = 0;
        for (PoolSpot const& spot : _poolSpots)
            if (_poolSet && Mechanic::ZoneSetAdd(me, _poolSet, spot.at, spot.radius, Ms(0)))
                ++added;
        Log("pools-rebuilt", Acore::StringFormat("pools={} re-added={} pct={:.1f} tag={}", _poolSpots.size(), added,
            pct, uint32(TAG_AV_POOL)));
    }

    void AddPool(Position const& at, float radius, char const* why)
    {
        if (!_poolSet)
            MakePoolSet();
        uint32 const id = _poolSet ? Mechanic::ZoneSetAdd(me, _poolSet, at, radius, Ms(0)) : 0;
        if (!id)
        {
            Log("pool-refused", Acore::StringFormat("why={} at={:.1f},{:.1f}", why, at.GetPositionX(),
                at.GetPositionY()));
            return;
        }
        _poolSpots.push_back({ at, radius });
        if (TempSummon* look = me->SummonCreature(NPC_AV_POOL, at, TEMPSUMMON_MANUAL_DESPAWN))
        {
            // The look stays on its spot: never zoned in (JustSummoned), passive and rooted.
            look->SetReactState(REACT_PASSIVE);
            look->SetControlled(true, UNIT_STATE_ROOT);
            look->SetObjectScale(PoolScale(radius));
            _poolLooks.Add(look);
        }
        Log("pool", Acore::StringFormat("why={} r={:.0f} at={:.1f},{:.1f} pools={} tag={}", why, radius,
            at.GetPositionX(), at.GetPositionY(), _poolSpots.size(), uint32(TAG_AV_POOL)));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Helpers
    // ----------------------------------------------------------------------------------------------------------------
    // The bots: ranged kill the Bloodkeepers first (heroic: every damage dealer, R-ST1 A, user 2026-12-20, CLEAR1:
    // ranged alone killed 0 of 10 and every feed snowballed); the pool looks are never targets; Tongues is dispelled
    // (a reward; Cause Insanity is never listed: section 7 #1 A, PB-ST). The tank aims the cone at the carriers (F75)
    // and, on heroic, off the pools (F77).
    void Describe()
    {
        BossMechanics::Descriptor d;
        d.targets.emplace_back(NPC_AV_BLOODKEEPER, int8(3),
            _heroic ? BossMechanics::Who::Dps : BossMechanics::Who::Ranged);
        d.ignores.emplace_back(NPC_AV_POOL);
        d.dispels.emplace_back(SPELL_AV_TONGUES, uint8(1));
        for (Player* p : RoomPlayers(me))
            if (IsCarrier(p))
                d.frontalAims.push_back(BossMechanics::FrontalAimEntry::ForUnit(p->GetGUID().GetRawValue()));
        if (_heroic)
            d.frontalProtects.emplace_back(NPC_AV_POOL);
        Mechanic::Describe(me, std::move(d));
    }

    uint32 CarrierCount() const
    {
        uint32 n = 0;
        for (Player* p : RoomPlayers(me))
            if (IsCarrier(p))
                ++n;
        return n;
    }

    void Log(char const* what, std::string const& detail) const
    {
        LogFiring(me, kKey, what, uint32(_fightMs), detail);
    }

    // Rule 156: one line at the fight's end with the counters.
    void Summary(char const* end)
    {
        if (!_engaged)
            return;
        _engaged = false;
        LogSummary(me, kKey, Acore::StringFormat("end={} t={}s heroic={} infected={} jumps={} plague-ticks={} "
            "drains={} drunk-carriers={} drunk-clean={} cured={} novas={} keepers={} killed={} fed={} feeds={} "
            "pools={} tongues={} lashes={} insanities={}", end, _fightMs / 1000, _heroic ? 1 : 0, _infected, _jumps,
            _plagueTicks, _drains, _carriersDrunk, _cleanDrunk, _cured, _novas, _keepersSent, _keepersKilled,
            _keepersFed, _feeds, _poolSpots.size(), _tongues, _lashes, _insanities));
    }

    // RB-1: every aura, shape, helper, latch and clock of a pull, in one place (reset, evade, death, a new pull).
    void Cleanup()
    {
        ClearDrain();
        for (MechanicHandle* h : { &_spread, &_poolSet })
        {
            if (*h)
                Mechanic::Cancel(me, *h);
            *h = MechanicHandle();
        }
        _poolSpots.clear();
        _poolSetPct = 0.f;
        _poolLooks.DespawnAll(me);
        _poolLooks.Clear();
        if (me->IsAlive())
            _bars.Cancel(me);
        _bars.Reset();
        summons.DespawnAll();
        _keeperFlame.clear();
        if (me->IsInWorld())
            for (auto const& ref : me->GetMap()->GetPlayers())
                if (Player* p = ref.GetSource())
                    for (uint32 aura : { uint32(SPELL_AV_CORRUPTED_BLOOD), uint32(SPELL_AV_DRAINED),
                        uint32(SPELL_AV_TONGUES), uint32(SPELL_AV_CAUSE_INSANITY), uint32(SPELL_AV_LASH_STUN),
                        uint32(SPELL_AV_LASH_DISARM) })
                        p->RemoveAurasDueToSpell(aura);
        me->RemoveAurasDueToSpell(SPELL_AV_FED_FLAME);
        _toCure.clear();
        _flameFeeds = {};
        _feeds = 0;
        _waves = 0;
        _cureAt = 0;
        _drainRetryAt = 0;
        _plagueDue = 0;
        _keeperDue = 0;
        _infected = 0;
        _jumps = 0;
        _plagueTicks = 0;
        _drains = 0;
        _carriersDrunk = 0;
        _cleanDrunk = 0;
        _cured = 0;
        _novas = 0;
        _keepersSent = 0;
        _keepersKilled = 0;
        _keepersFed = 0;
        _tongues = 0;
        _lashes = 0;
        _insanities = 0;
        _ceilingLogged = false;
        _carriersChanged = false;
        _arena.Reset();
    }

    DungeonKit::ArenaGuard _arena;
    DungeonKit::BarLatch _bars{ kLogDungeon, kKey };
    SunkenTempleShared::SummonSet _poolLooks;       // the spat pools' looks (302151)
    std::map<ObjectGuid, uint32> _keeperFlame;      // every walking Bloodkeeper and its flame
    std::array<uint32, Tune::kFlames> _flameFeeds{};
    std::vector<PoolSpot> _poolSpots;
    GuidSet _toCure;
    MechanicHandle _spread;
    MechanicHandle _frontal;
    MechanicHandle _soak;
    MechanicHandle _tankHold;               // the tank's Spot while the bar runs
    ObjectGuid _planted;                    // the tank Drain Blood planted (out of the Spread until the cure)
    MechanicHandle _poolSet;
    float _poolSetPct = 0.f;
    uint64 _fightMs = 0;                    // ms since the pull: every timer of the fight
    uint64 _plagueDue = 0;
    uint64 _keeperDue = 0;
    uint64 _cureAt = 0;
    uint64 _drainRetryAt = 0;
    uint32 _feeds = 0;
    uint32 _waves = 0;
    uint32 _infected = 0;
    uint32 _jumps = 0;
    uint32 _plagueTicks = 0;
    uint32 _drains = 0;
    uint32 _carriersDrunk = 0;
    uint32 _cleanDrunk = 0;
    uint32 _cured = 0;
    uint32 _novas = 0;
    uint32 _keepersSent = 0;
    uint32 _keepersKilled = 0;
    uint32 _keepersFed = 0;
    uint32 _tongues = 0;
    uint32 _lashes = 0;
    uint32 _insanities = 0;
    bool _heroic = false;
    bool _engaged = false;
    bool _ceilingLogged = false;
    bool _carriersChanged = false;          // OnPoolHit made a carrier: RefreshSpread and Describe next tick
};

// ---------------------------------------------------------------------------------------------------------------------
// 302150 Hakkari Bloodkeeper: enters by a door and walks (2.2 yd/s, the kit's Walker) to the flame the Avatar gave it;
// never attacks. At its flame it tells him (SetGUID) and he feeds it; killed, he frees the flame
// (SummonedCreatureDies).
// Rule 29 every tick.
// ---------------------------------------------------------------------------------------------------------------------
struct npc_hakkari_bloodkeeper_rework : public ScriptedAI
{
    explicit npc_hakkari_bloodkeeper_rework(Creature* creature) : ScriptedAI(creature)
    {
    }

    void Reset() override
    {
        me->SetReactState(REACT_PASSIVE);
    }

    void AttackStart(Unit* /*who*/) override { }
    void MoveInLineOfSight(Unit* /*who*/) override { }
    void EnterEvadeMode(EvadeReason /*why*/) override { }   // the Avatar's Cleanup despawns it

    void SetData(uint32 type, uint32 value) override
    {
        if (type != kDataFlame || value >= Tune::kFlames)
            return;
        _flame = value;
        Walk();
    }

    void DoAction(int32 action) override
    {
        if (action == kActionArrived)
            Arrived();
        else if (action == kActionStuck && !_arrived)
            Walk();     // a stun or a root held it: walk on
    }

    void JustDied(Unit* /*killer*/) override
    {
        _walker.Stop(me);
    }

    void UpdateAI(uint32 diff) override
    {
        SunkenTempleRework::NoAssist(me);   // rule 29: every boss add, every tick
        if (!_arrived)
            _walker.Update(me, diff);
    }

private:
    void Walk()
    {
        if (_flame >= Tune::kFlames || !me->IsAlive())
            return;
        SunkenTempleShared::WalkSpec spec;
        spec.speed = Tune::kKeeperSpeed;
        spec.reach = Tune::kKeeperReachYd;
        spec.onArrive = [](Creature* walker, WorldObject* /*target*/)
        {
            if (walker && walker->IsAIEnabled)
                walker->AI()->DoAction(kActionArrived);
        };
        spec.onStuck = [](Creature* walker)
        {
            if (walker && walker->IsAIEnabled)
                walker->AI()->DoAction(kActionStuck);
        };
        Point3 const& f = kAvatarFlames[_flame];
        _walker.StartAt(me, Position(f.x, f.y, f.z, 0.f), std::move(spec));
    }

    void Arrived()
    {
        if (_arrived || !me->IsAlive())
            return;
        _arrived = true;
        TempSummon* self = me->ToTempSummon();
        Unit* summoner = self ? self->GetSummonerUnit() : nullptr;
        Creature* boss = summoner ? summoner->ToCreature() : nullptr;
        if (boss && boss->IsAlive() && boss->IsAIEnabled)
            boss->AI()->SetGUID(me->GetGUID(), kGuidKeeperArrived);
    }

    SunkenTempleShared::Walker _walker;
    uint32 _flame = Tune::kFlames;
    bool _arrived = false;
};

// ---------------------------------------------------------------------------------------------------------------------
// 301620 the start object at the focus (replaces the Egg of Hakkar and the stock event; the rev spawns it). Any player
// out of combat, slot 7 neither fighting nor DONE, nobody already started: the Shade of Hakkar (a look) stands at the
// focus, both doors close, and 5 s later the Avatar. Not a hard mode trigger: bots (DC's `use` step) may use it.
// ---------------------------------------------------------------------------------------------------------------------
struct go_sunk_avatar_focus : public GameObjectAI
{
    explicit go_sunk_avatar_focus(GameObject* go) : GameObjectAI(go)
    {
    }

    // Cold restart (rule 7) and every reset of the event: used while slot 7 is DONE, ready otherwise.
    void Reset() override
    {
        _countdownMs = 0;
        InstanceScript* instance = SunkInstance(me);
        bool const done = instance && SlotState(instance, kSlot) == DONE;
        if (done)
        {
            me->SetGameObjectFlag(GO_FLAG_NOT_SELECTABLE);
            me->SetGoState(GO_STATE_ACTIVE);
        }
        else
        {
            me->RemoveGameObjectFlag(GO_FLAG_NOT_SELECTABLE);
            me->SetGoState(GO_STATE_READY);
        }
    }

    bool GossipHello(Player* player, bool /*reportUse*/) override
    {
        if (!player)
            return true;
        char const* refusal = Refusal(player);
        if (refusal)
        {
            ChatHandler(player->GetSession()).SendNotification(refusal);
            return true;
        }
        Start(player);
        return true;
    }

    void UpdateAI(uint32 diff) override
    {
        if (!_countdownMs)
            return;
        if (_countdownMs > diff)
        {
            _countdownMs -= diff;
            return;
        }
        _countdownMs = 0;
        SummonAvatar();
    }

private:
    Creature* LiveAvatar() const
    {
        InstanceScript* instance = SunkInstance(me);
        if (!instance)
            return nullptr;
        Creature* avatar = ObjectAccessor::GetCreature(*me, instance->GetGuidData(kGuidBossBase + kSlot));
        return (avatar && avatar->IsAlive()) ? avatar : nullptr;
    }

    char const* Refusal(Player* player) const
    {
        InstanceScript* instance = SunkInstance(me);
        if (!instance)
            return "Nothing answers.";
        uint32 const state = SlotState(instance, kSlot);
        if (state == DONE)
            return "The Avatar of Hakkar is already slain.";
        if (state == IN_PROGRESS || _countdownMs || LiveAvatar())
            return "The ritual is already under way.";
        if (!player->IsAlive() || player->IsInCombat())
            return "You cannot begin the ritual while you fight.";
        return nullptr;
    }

    void Start(Player* player)
    {
        me->SetGameObjectFlag(GO_FLAG_NOT_SELECTABLE);
        me->SetGoState(GO_STATE_ACTIVE);
        SetDoors(me, false);
        DespawnShade(me);
        me->SummonCreature(NPC_SHADE_OF_HAKKAR, kAvatarFocus.x, kAvatarFocus.y, kAvatarFocus.z, kAvatarFocus.o,
            TEMPSUMMON_TIMED_DESPAWN, Tune::kAvatarDelayMs + 500);
        _countdownMs = Tune::kAvatarDelayMs;
        LogEvent("start", Acore::StringFormat("by={} bot={} in-room={}", player->GetName(),
            IsBotPlayer(player) ? 1 : 0, RoomPlayers(me).size()));
    }

    // The 5 s are up: him at the focus, or (nobody left in the room) the event resets.
    void SummonAvatar()
    {
        if (RoomPlayers(me).empty())
        {
            ResetEvent(me, "nobody-in-room");
            return;
        }
        if (LiveAvatar())
            return;
        TempSummon* avatar = me->SummonCreature(kEntry, kAvatarFocus.x, kAvatarFocus.y, kAvatarFocus.z,
            kAvatarFocus.o, TEMPSUMMON_MANUAL_DESPAWN);
        DespawnShade(me);
        if (!avatar)
        {
            ResetEvent(me, "summon-failed");
            return;
        }
        LogEvent("avatar", Acore::StringFormat("summoned at ({:.1f}, {:.1f})", kAvatarFocus.x, kAvatarFocus.y));
    }

    uint32 _countdownMs = 0;
};

// ---------------------------------------------------------------------------------------------------------------------
// `.dbtest sunk avatar <subcommand>`
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    boss_avatar_of_hakkar_rework* FindAvatarAI(ChatHandler* handler)
    {
        Creature* boss = SunkenTempleTest::FindBoss(handler, AvatarOfHakkar::kEntry);
        if (!boss)
            return nullptr;
        auto* ai = boss->IsAIEnabled ? dynamic_cast<boss_avatar_of_hakkar_rework*>(boss->AI()) : nullptr;
        if (!ai)
            handler->SendErrorMessage("{}",
                "The Avatar of Hakkar is not running boss_avatar_of_hakkar_rework (check the ScriptName).");
        return ai;
    }

    bool Fire(ChatHandler* handler, boss_avatar_of_hakkar_rework::TestMechanic mechanic, char const* what)
    {
        boss_avatar_of_hakkar_rework* ai = FindAvatarAI(handler);
        if (!ai)
            return false;
        Player* gm = handler->GetSession() ? handler->GetSession()->GetPlayer() : nullptr;
        std::string const error = ai->TestFire(mechanic, gm);
        if (!error.empty())
        {
            handler->SendErrorMessage("{}", error);
            return false;
        }
        handler->PSendSysMessage("Avatar of Hakkar: {} fired ({}).", what, ai->HeroicNumbers() ? "heroic numbers"
            : "normal numbers");
        return true;
    }

    bool HandleInfo(ChatHandler* handler)
    {
        return SunkenTempleTest::ShowBossInfo(handler, AvatarOfHakkar::kEntry, SLOT_AVATAR);
    }

    bool HandleState(ChatHandler* handler)
    {
        boss_avatar_of_hakkar_rework* ai = FindAvatarAI(handler);
        if (!ai)
            return false;
        handler->PSendSysMessage("Avatar of Hakkar: {}", ai->TestState());
        return true;
    }

    bool HandleCorrupt(ChatHandler* handler)
    {
        return Fire(handler, boss_avatar_of_hakkar_rework::TestMechanic::Corrupt,
            "Corrupted Blood (2 / 3 new carriers and the emote)");
    }

    bool HandleNova(ChatHandler* handler)
    {
        return Fire(handler, boss_avatar_of_hakkar_rework::TestMechanic::Nova, "Blood Nova (everyone in the room)");
    }

    bool HandleDrain(ChatHandler* handler)
    {
        return Fire(handler, boss_avatar_of_hakkar_rework::TestMechanic::Drain,
            "Drain Blood (the 3 s bar, the Frontal and the carriers' Soak)");
    }

    bool HandleKeeper(ChatHandler* handler)
    {
        return Fire(handler, boss_avatar_of_hakkar_rework::TestMechanic::Keeper,
            "a Bloodkeeper wave (normal one, heroic one from each door)");
    }

    bool HandleFeed(ChatHandler* handler)
    {
        return Fire(handler, boss_avatar_of_hakkar_rework::TestMechanic::Feed,
            "a feeding (the nearest unfed flame to the focus; heal, stack, yell, heroic unlock)");
    }

    bool HandlePool(ChatHandler* handler)
    {
        return Fire(handler, boss_avatar_of_hakkar_rework::TestMechanic::Pool,
            "a 4 yd spat pool at your feet (the heroic ZoneSet; any difficulty for the look)");
    }

    // Opens the doors and readies the start object (not while he fights).
    bool HandleReset(ChatHandler* handler)
    {
        InstanceScript* instance = SunkenTempleTest::GmInstance(handler);
        if (!instance)
            return false;
        if (SlotState(instance, SLOT_AVATAR) == IN_PROGRESS)
        {
            handler->SendErrorMessage("{}", "The Avatar is fighting: wipe or kill him first.");
            return false;
        }
        Player* gm = handler->GetSession() ? handler->GetSession()->GetPlayer() : nullptr;
        if (!gm)
            return false;
        ResetEvent(gm, "gm");
        handler->PSendSysMessage("Avatar of Hakkar: doors opened, the start object refreshed (slot 7 {}).",
            SlotState(instance, SLOT_AVATAR) == DONE ? "DONE: it stays used" : "open: it is ready");
        return true;
    }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info",    HandleInfo,    SEC_GAMEMASTER, Console::No },
            { "state",   HandleState,   SEC_GAMEMASTER, Console::No },
            { "corrupt", HandleCorrupt, SEC_GAMEMASTER, Console::No },
            { "nova",    HandleNova,    SEC_GAMEMASTER, Console::No },
            { "drain",   HandleDrain,   SEC_GAMEMASTER, Console::No },
            { "keeper",  HandleKeeper,  SEC_GAMEMASTER, Console::No },
            { "feed",    HandleFeed,    SEC_GAMEMASTER, Console::No },
            { "pool",    HandlePool,    SEC_GAMEMASTER, Console::No },
            { "reset",   HandleReset,   SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_avatar_of_hakkar_rework()
{
    RegisterDungeonReworkCreatureAI(boss_avatar_of_hakkar_rework, SunkenTempleRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_hakkari_bloodkeeper_rework, SunkenTempleRework::kInstanceScriptName);
    RegisterDungeonReworkGameObjectAI(go_sunk_avatar_focus, SunkenTempleRework::kInstanceScriptName);
    SunkenTempleTest::RegisterBoss(kKey, TestCommands());
}
