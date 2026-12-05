/*
 * mod-dungeon-bosses, Zul'Gurub D6: Bloodlord Mandokir (boss_mandokir_rework; creature 11382), "Ding!", the boss who
 * levels (SPEC docs/dungeons/zul-gurub-rework.md "## Bloodlord Mandokir", MK1-MK14, rulings 109-113; HANDOFF section
 * 3.7.6, section 7 #19 A, #25 A as amended by KT-R, Df-18, Df-19). The raid boss frame (DungeonKit::RaidBossAI) owns
 * the count, the health per player, the test knobs, the pull and kill lines, the loot count and the one end order;
 * this file runs his fight. Every number is MandokirLogic.h's.
 *
 *   start   the Vilebranch Speaker (stock npc_vilebranch_speaker, kept) dies: slot 6 SPECIAL; he rides Ohgan along his
 *           ledge to its edge, jumps to the plaza and runs to the fight spot, then pulls. After a wipe he goes back to
 *           the ledge and the Speaker stands again (Df-18: the instance's GetGuidData case for the Speaker)
 *   MK1     experience on his power bar, 100 a level: time (100 a minute; H every 45 s), avoidable hits (40 / the raid
 *           size; H 80), deaths (25; H 50, twice with the bleed), broken Gazes (5; H 25), Tributes (H 20). A level:
 *           +10% damage (H 15%) and size (capped), and the lessons: 2 Whirlwind, 3 Charge, 4 Execute, 5 the Charge
 *           ends in a Whirlwind; H 6 the Gaze 1 per 5, 7 two Charges, 8 Execute 1 per 10
 *   MK2     Ding!: the burst look and 20% (grown) to everyone fighting; Jin'do answers "Grats!" while he lives
 *   MK3     normal level 8: the hard enrage (+300%: his melee; his percents x4), 7:00 by time alone
 *   MK4     10 chained spirits (stock 15117 on the ten nearest on-floor stock spots, section 7 #19 A). Normal: the
 *           nearest unspent spirit flies to a death and raises them 5 s later at full health (spent)
 *   MK5     Threatening Gaze every 20 s on 1 per 10 (H 1 per 5 from level 6), tanks included: a 2 s cast, 1 s grace,
 *           6 s; acting (a cast, a swing, a taunt) takes the Guillotine (80% grown; H kills) and pays him. Bots: BM's
 *           Quiet (NoAttack, AllowMove) and the event taunt swap when a tank is watched
 *   MK6     Whirlwind (level 2) every 25 s: 1.5 s windup, 4 s of an 8 yd circle on him, 30% a second (grown)
 *   MK7     Charge (level 3) every 30 s at the farthest player (H two from level 7): a 6 yd lane, 1.5 s, 50% (grown)
 *           and a 2 s knockdown; the farthest bot aims it off the raid (BM AimOff); from level 5 a Whirlwind where he
 *           lands; then back to his tank, threat untouched
 *   MK8     Execute (level 4) every 30 s (offset 15): the player with the least health is marked; 4 s later, below
 *           50%, he leaps and kills them. Bots: the healers' priority on the mark (HealUntilEntry)
 *   MK9     Warlord's Shout every 20 s (offset 12): 15% (H 20%), grown, to everyone fighting
 *   MK10    Mortal Strike (stock 16856) on his tank every 15 s
 *   MK11    Ohgan (npc_zg_mandokir_ohgan): the off tank's; 30,000 a player; gains his master's levels; Sunder Armor and
 *           Thrash; his death: Mandokir's Frenzy for 20 s
 *   MK12    Raptor's Leap every 20 s (offset 10): a random player's spot, 1.5 s, 6 yd, 40% (grown); H the bleed, and a
 *           death with it pays twice
 *   MK13    (H) Tributes every 45 s, 1 per 5, run in from the 45 yd edge; one that reaches him is beheaded (20)
 *   MK14    (H) the spirit run: KT-R's SpiritForm catches the killing blow, the ghost (the Spirit of Redemption look by
 *           display, never form 32: KT-R) is sent to the room's entry and raised at full health by the chained
 *           spirit it reaches; 8 evil spirits (3 yd) wander the corridor and stun a ghost for 3 s
 *
 * Bots: the descriptor (Tributes first, Ohgan the assist tank's and ignored by the damage dealers, the Execute mark
 * on the heal priority, the event taunt swap on him and on Ohgan), BM's Quiet for the Gaze, Spots for the ghosts.
 * `.dbtest zg mandokir <subcommand>` fires one mechanic now (the table at the end).
 *
 * Mirrored stock code (AGENTS.md credit rule): the Speaker gate and the ride down, Ohgan as his mount and add with
 * Sunder Armor and Thrash on their stock clocks, the chained spirits round the plaza, the yells and Jin'do's "Grats!",
 * the Frenzy and its emote when Ohgan dies, Summon Player on an unreachable player are
 * src/server/scripts/EasternKingdoms/ZulGurub/boss_mandokir.cpp's behavior (git blame -w authors in the STAGE-D6
 * report), rewritten on the raid frame. The stock npc_vilebranch_speaker and npc_chained_spirit AIs are used as they
 * are. Nothing else is mirrored.
 */

#include "Chat.h"
#include "ChatCommand.h"
#include "Containers.h"
#include "Creature.h"
#include "CreatureScript.h"
#include "DungeonKit.h"
#include "DungeonKitArena.h"
#include "ArenaGuard.h"
#include "DungeonKitRaid.h"
#include "DungeonKitRaidUnits.h"
#include "DungeonKitSpirit.h"
#include "GameTime.h"
#include "InstanceScript.h"
#include "MandokirLogic.h"
#include "Map.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "PlayerScript.h"
#include "Random.h"
#include "ScriptedCreature.h"
#include "Spell.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include "WorldPacket.h"
#include "ZulGurubKit.h"
#include "ZulGurubRework.h"
#include "ZulGurubTestCommand.h"
#include <algorithm>
#include <array>
#include <functional>
#include <limits>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

using namespace Acore::ChatCommands;
using namespace ZulGurubRework;
using namespace ZgMandokir;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;

namespace
{
    uint32 constexpr kNever = std::numeric_limits<uint32>::max();

    // The raid's loot (WP L-2): max(1, floor(held / 5)) distinct items of this pool at OnKill, the Normal pool or the
    // Heroic pool (reference_loot_template; apps/dbc-tools/source/items/zul_gurub_loot.py).
    uint32 constexpr kLootListNormal = 1700912;
    uint32 constexpr kLootListHeroic = 1700913;

    // The bars are named casts with InterruptFlags 0, started with the flag that skips the school lockout.
    TriggerCastFlags constexpr kBarCastFlags = TRIGGERED_IGNORE_GCD;
    // The ride's movement ids.
    uint32 constexpr kRidePointEdge = 1;
    uint32 constexpr kRidePointLanding = 2;
    uint32 constexpr kRidePointSpot = 3;

    Milliseconds Ms(uint32 ms)
    {
        return Milliseconds(ms);
    }

    uint64 NowMs()
    {
        return uint64(GameTime::GetGameTimeMS().count());
    }

    std::string Until(uint32 at, uint32 now)
    {
        if (at == kNever)
            return "-";
        return at > now ? std::to_string((at - now) / 1000) + "s" : std::string("now");
    }

    Position PositionOf(Point3 const& p)
    {
        return Position(p.x, p.y, p.z, p.o);
    }

    // A spot of the room on the floor the engine sees (the navmesh z is a hint; RB-13).
    Position FloorAt(WorldObject const* ref, Point3 const& p)
    {
        float z = ref->GetMapHeight(p.x, p.y, p.z + 3.f);
        if (z <= INVALID_HEIGHT || std::fabs(z - p.z) > 4.f)
            z = p.z;
        return Position(p.x, p.y, z, p.o);
    }

    // The plaza for the bots' bounds and the Charge's aim (rule 19, rule 29).
    BossMechanics::SpotBounds const& PlazaBounds()
    {
        static BossMechanics::SpotBounds const bounds = BossMechanics::SpotBounds().Circle(
            Position(kFightSpot.x, kFightSpot.y, kFightSpot.z), kPlazaRadiusYd - 2.f, kPlazaZMin, kPlazaZMax);
        return bounds;
    }

    DungeonKit::Arena PlazaArena()
    {
        return DungeonKit::Arena(DungeonKit::ArenaRegion::Circle(DungeonKit::Vec2{ kFightSpot.x, kFightSpot.y },
            kPlazaRadiusYd, kPlazaZMin, kPlazaZMax));
    }

    DungeonKit::ArenaGuardOptions PlazaLeash()
    {
        DungeonKit::LeashSpec spec;
        spec.bossGraceMs = Tune::kArenaBossGraceMs;
        return DungeonKit::LeashPreset("zg mandokir arena", spec);
    }

    // Everyone eligible but the ghosts (rule 14: a runner is held elsewhere by the script).
    BossMechanics::Eligibility NoGhosts()
    {
        BossMechanics::Eligibility e;
        e.excludeAuras = { SPELL_GHOST };
        return e;
    }

    // The ghosts only (the evil spirits' circles).
    BossMechanics::Eligibility GhostsOnly()
    {
        BossMechanics::Eligibility e;
        e.auraSpell = SPELL_GHOST;
        e.minStacks = 1;
        return e;
    }

    // A raid boss emote to everyone on the map, built at run time (the spirit's count: no creature_text can format
    // it). English only.
    void MapEmote(WorldObject* source, std::string const& text)
    {
        if (!source || !source->IsInWorld())
            return;
        WorldPacket data;
        ChatHandler::BuildChatPacket(data, CHAT_MSG_RAID_BOSS_EMOTE, LANG_UNIVERSAL, source, nullptr, text);
        for (auto const& ref : source->GetMap()->GetPlayers())
            if (Player* p = ref.GetSource())
                p->SendDirectMessage(&data);
    }

    // An aura's stack count set by script, reasserted each beat (rule 31); 0 removes it.
    void SetStacks(Unit* unit, uint32 spell, uint32 stacks, Unit* caster)
    {
        if (!unit)
            return;
        if (!stacks)
        {
            unit->RemoveAurasDueToSpell(spell);
            return;
        }
        Aura* aura = unit->GetAura(spell);
        if (!aura)
            aura = caster ? caster->AddAura(spell, unit) : unit->AddAura(spell, unit);
        if (aura && aura->GetStackAmount() != stacks)
            aura->SetStackAmount(uint8(std::min<uint32>(stacks, 255)));
    }

    // What the registry's callbacks and the damage hook hand the update (RB-19: never act inside them; guids only).
    struct HitQueue
    {
        uint32 fight = 0;
        std::vector<std::pair<uint32, ObjectGuid>> hits;    // (cast id, player): an avoidable hit
        std::vector<ObjectGuid> caught;                     // (H) ghosts caught by the spirit form
    };

    // What occupies him (no melee, no other job meanwhile).
    enum class Seq : uint8
    {
        None,
        GazeCast,
        WhirlWindup,
        WhirlSpin,
        ChargeWarn,
        ChargeMove,
        ChargeSettle,
        Leap,
    };

    char const* SeqName(Seq s)
    {
        switch (s)
        {
            case Seq::None: return "free";
            case Seq::GazeCast: return "gaze-cast";
            case Seq::WhirlWindup: return "whirlwind-windup";
            case Seq::WhirlSpin: return "whirlwind-spin";
            case Seq::ChargeWarn: return "charge-warn";
            case Seq::ChargeMove: return "charging";
            case Seq::ChargeSettle: return "charge-settle";
            case Seq::Leap: return "leap";
        }
        return "-";
    }

    // The jobs that need him free, in their order of precedence.
    enum class Job : uint8
    {
        ExecuteKill,
        Guillotine,
        Gaze,
        Charge,
        Whirlwind,
        MortalStrike,
    };

    struct Pending
    {
        Job job = Job::MortalStrike;
        ObjectGuid target;
        uint32 since = 0;
    };

    struct Watch
    {
        ObjectGuid player;
        bool punished = false;
    };

    struct Mark
    {
        ObjectGuid player;
        uint32 checkAt = 0;
    };

    struct Raise
    {
        ObjectGuid player;
        std::size_t spirit = 0;
        uint32 at = 0;
        Position corpse;
    };

    struct RaptorLeap
    {
        Position at;
        uint32 jumpAt = 0;
        uint32 landAt = 0;
        bool jumped = false;
    };

    struct Tribute
    {
        ObjectGuid guid;
        uint32 beheadAt = kNever;
    };

    // Everything one fight owns (RB-1: reset as one value at the pull and at the end; nothing is saved, RB-2).
    struct FightState
    {
        // MK1: experience paid by events (time is computed from the fight clock).
        uint64 eventXp = 0;
        uint32 level = 1;
        bool enraged = false;

        // the timers (the beat grid; a job slips while he is busy, the grid does not)
        uint32 gazeAt = 0;
        uint32 whirlwindAt = 0;
        uint32 chargeAt = 0;
        uint32 executeAt = 0;
        uint32 shoutAt = 0;
        uint32 leapAt = 0;
        uint32 mortalStrikeAt = 0;
        uint32 tributeAt = kNever;

        // what he is doing
        Seq seq = Seq::None;
        uint32 seqUntil = 0;
        std::vector<Pending> jobs;
        // a Charge in progress: its targets (farthest first) and the lane up now
        std::vector<ObjectGuid> chargeTargets;
        std::size_t chargeIndex = 0;
        Position chargeDest;
        MechanicHandle chargeLane;
        bool spinAfterCharge = false;
        bool landingSpin = false;
        // a leap in progress
        ObjectGuid leapTarget;
        Job leapJob = Job::Guillotine;

        // MK5 the watch
        std::vector<Watch> watched;
        uint32 watchFrom = kNever;
        uint32 watchUntil = 0;
        uint32 gazePollMs = 0;

        // MK8 the marks
        std::vector<Mark> marks;

        // MK4 the spirits (the stock index order of kSpiritSpots)
        std::array<ObjectGuid, kSpiritCount> spirits{};
        std::array<bool, kSpiritCount> spent{};
        std::array<bool, kSpiritCount> reserved{};
        std::vector<Raise> raises;

        // MK14 (H) the run
        std::map<ObjectGuid, std::size_t> ghostTarget;      // a ghost -> the spirit its Spot points at
        std::map<ObjectGuid, MechanicHandle> ghostSpot;
        std::set<ObjectGuid> ghosts;                        // caught and running (raised or expired leave it)
        std::set<ObjectGuid> insideEvil;                    // a ghost touching an evil spirit now
        std::vector<ObjectGuid> evilSpirits;
        std::vector<MechanicHandle> evilZones;
        uint32 evilPollMs = 0;

        // MK11 / MK12 Ohgan
        ObjectGuid ohgan;
        bool ohganDead = false;
        uint32 handBackAt = 0;                              // R-FW M1: the next hand back allowed
        std::vector<RaptorLeap> raptorLeaps;

        // MK13 (H)
        std::vector<Tribute> tributes;
        std::size_t tributeSpot = 0;

        // avoidable hits: (cast id) -> who paid already (once per player per cast)
        uint32 nextCast = 1;
        std::map<uint32, std::set<ObjectGuid>> paid;
        std::vector<MechanicHandle> tracked;

        // counts (the kill line, `.dbtest zg mandokir state`)
        uint32 deaths = 0;
        uint32 hits = 0;
        uint32 gazes = 0;
        uint32 guillotines = 0;
        uint32 whirlwinds = 0;
        uint32 charges = 0;
        uint32 executeMarks = 0;
        uint32 executeKills = 0;
        uint32 shouts = 0;
        uint32 leaps = 0;
        uint32 tributesSent = 0;
        uint32 tributesBeheaded = 0;
        uint32 raised = 0;
        uint32 caught = 0;
        uint32 stuns = 0;
    };

    // The ride down (out of combat; Df-18).
    enum class Ride : uint8
    {
        Waiting,        // on the ledge, the Speaker alive
        ToEdge,
        Jumping,
        ToSpot,
        Down,           // at the fight spot, waiting for the pull
    };

    char const* RideName(Ride r)
    {
        switch (r)
        {
            case Ride::Waiting: return "waiting";
            case Ride::ToEdge: return "to-edge";
            case Ride::Jumping: return "jumping";
            case Ride::ToSpot: return "to-spot";
            case Ride::Down: return "down";
        }
        return "-";
    }
}

struct boss_mandokir_rework : public DungeonKit::RaidBossAI
{
    explicit boss_mandokir_rework(Creature* creature)
        : RaidBossAI(creature, kSlot, MakeSpec()), _queue(std::make_shared<HitQueue>())
    {
        _arena.Configure(PlazaArena(), PlazaLeash());
    }

    static DungeonKit::RaidBossSpec MakeSpec()
    {
        DungeonKit::RaidBossSpec spec;
        spec.dungeon = kLogDungeon;
        spec.key = kKey;
        spec.healthPerPlayer = Tune::kHealthPerPlayer;
        spec.heroicHealthPerPlayer = Tune::kHeroicHealthPerPlayer;
        // The players' auras of the fight (stripped map-wide at its end by the frame).
        spec.fightAuras = { SPELL_GAZE, SPELL_EXECUTE_MARK, SPELL_KNOCKDOWN, SPELL_LEAP_BLEED, SPELL_GHOST,
            SPELL_GHOST_STUN };
        // No hard mode (ruling 4).
        spec.hardModeLoot = false;
        return spec;
    }

    static boss_mandokir_rework* Of(Unit* unit)
    {
        Creature* c = unit ? unit->ToCreature() : nullptr;
        if (!c || c->GetEntry() != kEntry || !c->IsAIEnabled)
            return nullptr;
        return dynamic_cast<boss_mandokir_rework*>(c->AI());
    }

    // The fighting Mandokir of `obj`'s instance (his slot's guid), else nullptr.
    static boss_mandokir_rework* InInstanceOf(WorldObject const* obj)
    {
        InstanceScript* instance = obj ? ZulGurubKit::ZgInstance(obj) : nullptr;
        if (!instance)
            return nullptr;
        Creature* boss = ObjectAccessor::GetCreature(*obj, instance->GetGuidData(kSlot));
        boss_mandokir_rework* ai = Of(boss);
        return ai && ai->InFight() ? ai : nullptr;
    }

    // ---- what the spell script and the add AIs ask -------------------------------------------------------------

    uint32 Level() const { return _f.level; }
    Creature* Self() const { return me; }

    // His percent hits (spell_zg_mandokir_hit): the level-1 percent grown by his levels (x4 enraged).
    float HitPctFor(uint32 spellId) const
    {
        bool const heroic = Heroic();
        switch (spellId)
        {
            case SPELL_DING_HIT: return DingPct(_f.level, heroic, _f.enraged);
            case SPELL_SHOUT_HIT: return ShoutPct(_f.level, heroic, _f.enraged);
            case SPELL_GUILLOTINE: return GrownPct(Tune::kGuillotinePct, _f.level, heroic, _f.enraged);
            default: return 0.f;
        }
    }

    // MK11: Ohgan died (his AI).
    void OhganDied(Creature* ohgan)
    {
        if (!InFight() || _f.ohganDead)
            return;
        _f.ohganDead = true;
        _f.raptorLeaps.clear();
        me->CastSpell(me, SPELL_FRENZY, true);
        Talk(EMOTE_OHGAN_DIED);
        if (instance)
            instance->SetBossState(DATA_OHGAN, DONE);
        LogCycle("ohgan", Acore::StringFormat("died at={}s frenzy={}s killer_level={}", FightMs() / 1000,
            Tune::kFrenzyMs / 1000, _f.level));
        (void)ohgan;
    }

    // MK13 (H): a Tribute reached him (its AI): it kneels, he beheads it 1.5 s later.
    void TributeArrived(Creature* tribute)
    {
        if (!InFight() || !tribute)
            return;
        for (Tribute& t : _f.tributes)
            if (t.guid == tribute->GetGUID() && t.beheadAt == kNever)
            {
                t.beheadAt = FightMs() + Tune::kBeheadDelayMs;
                Log("tribute", Acore::StringFormat("kneels guid={}", tribute->GetGUID().ToString()));
            }
    }

    // A player died in the instance (the PlayerScript). Deaths pay from any cause inside the fight.
    void PlayerDied(Player* player)
    {
        if (!InFight() || !player || player->IsGameMaster())
            return;
        // (H) a ghost that ran out of time: the death paid when it was caught.
        if (_f.ghosts.erase(player->GetGUID()))
        {
            DropGhost(player->GetGUID(), "expired");
            return;
        }
        if (!OnPlaza(player->GetPositionX(), player->GetPositionY(), player->GetPositionZ()))
            return;
        bool const heroic = Heroic();
        bool const bled = player->HasAura(SPELL_LEAP_BLEED);
        ++_f.deaths;
        GainXp(DeathXpMilli(heroic, bled), "death");
        Log("death", Acore::StringFormat("player={} bled={} xp={} deaths={}", player->GetName(), bled ? 1 : 0,
            DeathXpMilli(heroic, bled) / Tune::kMilli, _f.deaths));
        if (!heroic)
            SendSpirit(player);
    }

    // MK5: a watched player cast a spell (the PlayerScript; instants the poll cannot see).
    void PlayerCast(Player* player, Spell const* spell)
    {
        if (!InFight() || !player || !spell || spell->IsTriggered())
            return;
        uint32 const now = FightMs();
        if (now < _f.watchFrom || now >= _f.watchUntil)
            return;
        Acted(player, Acore::StringFormat("spell {}", spell->GetSpellInfo()->Id));
    }

    // ---- `.dbtest zg mandokir <mechanic>` -------------------------------------------------------------------------

    bool TestGaze() { return InFight() && (QueueJob(Job::Gaze), true); }
    bool TestWhirlwind() { return InFight() && (QueueJob(Job::Whirlwind), true); }
    bool TestCharge() { return InFight() && (QueueJob(Job::Charge), true); }
    bool TestExecute() { return InFight() && MarkExecute(FightMs()); }
    bool TestShout() { return InFight() && (Shout(), true); }
    bool TestLeap() { return InFight() && StartRaptorLeap(FightMs()); }
    bool TestTribute() { return InFight() && Heroic() && (SendTributes(), true); }
    bool TestXp(int32 xp)
    {
        if (!InFight() || xp <= 0)
            return false;
        GainXp(uint64(xp) * Tune::kMilli, "test");
        return true;
    }
    bool TestRide()
    {
        if (InFight() || _ride != Ride::Waiting || !AtLedge())
            return false;
        StartRide("test");
        return true;
    }

    void PrintState(ChatHandler* handler)
    {
        uint32 const now = FightMs();
        uint64 const total = TotalXp();
        handler->PSendSysMessage("mandokir: {} fight {}s held {} heroic {} hp {:.1f}% ride {} seq {}",
            InFight() ? "in" : "out of", now / 1000, Held(), Heroic() ? 1 : 0, me->GetHealthPct(), RideName(_ride),
            SeqName(_f.seq));
        handler->PSendSysMessage("mandokir: level {} xp {}.{:03d} (bar {}) enraged {} damage x{:.2f}", _f.level,
            total / Tune::kMilli, uint32(total % Tune::kMilli), MeterFor(total, Heroic()), _f.enraged ? 1 : 0,
            Growth(_f.level, Heroic(), _f.enraged));
        handler->PSendSysMessage("mandokir: gaze {} whirlwind {} charge {} execute {} shout {} leap {} ms {} tribute "
            "{} jobs {}", Until(_f.gazeAt, now), Until(_f.whirlwindAt, now), Until(_f.chargeAt, now),
            Until(_f.executeAt, now), Until(_f.shoutAt, now), Until(_f.leapAt, now), Until(_f.mortalStrikeAt, now),
            Until(_f.tributeAt, now), _f.jobs.size());
        handler->PSendSysMessage("mandokir: spirits {} left (reserved {}), raises pending {}, ghosts {} (catcher free "
            "{}), evil spirits {}, ohgan {}", SpiritsLeft(), Reserved(), _f.raises.size(), _f.ghosts.size(),
            _spirits.Free(), _f.evilSpirits.size(), _f.ohgan.IsEmpty() ? "-" : (_f.ohganDead ? "dead" : "up"));
        handler->PSendSysMessage("mandokir: deaths {} hits {} gazes {} guillotines {} whirlwinds {} charges {} execute "
            "{}/{} shouts {} leaps {} tributes {}/{} raised {} caught {} stuns {}", _f.deaths, _f.hits, _f.gazes,
            _f.guillotines, _f.whirlwinds, _f.charges, _f.executeKills, _f.executeMarks, _f.shouts, _f.leaps,
            _f.tributesBeheaded, _f.tributesSent, _f.raised, _f.caught, _f.stuns);
        handler->PSendSysMessage("mandokir: {}", StateLine());
    }

protected:
    // ---- the frame's hooks ------------------------------------------------------------------------------------------

    void OnReset() override
    {
        _ride = Ride::Waiting;
        _rideStartMs = 0;
        if (instance)
            instance->SetBossState(DATA_OHGAN, NOT_STARTED);
        if (AtLedge())
            OnLedge("reset");
    }

    // A GM or DC pull from the ledge skips the ride (`.dbtest zg pull mandokir`).
    void PullTarget(Player* who) override
    {
        if (AtLedge() || _ride != Ride::Down)
            FinishRide("pull", false);
        RaidBossAI::PullTarget(who);
    }

    bool OnTeleportUnreacheablePlayer(Player* player) override
    {
        // Stock: Summon Player on a player he cannot reach.
        if (player && InFight())
            DoCast(player, kStockSummonPlayer, true);
        return player != nullptr;
    }

    void OnPull(Unit* /*who*/) override
    {
        _f = FightState{};
        ++_serial;
        _queue->fight = _serial;
        _queue->hits.clear();
        _queue->caught.clear();
        _wipeReturn = false;
        _ride = Ride::Down;
        bool const heroic = Heroic();
        uint32 const now = FightMs();

        me->Dismount();
        me->SetImmuneToAll(false);
        me->SetHomePosition(me->GetPosition());
        _arena.Engage(me);
        Talk(YELL_PULL);

        _f.gazeAt = NextOnGrid(now + 1, Tune::kGazeEveryMs, Tune::kGazeOffsetMs);
        _f.whirlwindAt = NextOnGrid(now + 1, Tune::kWhirlwindEveryMs, Tune::kWhirlwindOffsetMs);
        _f.chargeAt = NextOnGrid(now + 1, Tune::kChargeEveryMs, Tune::kChargeOffsetMs);
        _f.executeAt = NextOnGrid(now + 1, Tune::kExecuteEveryMs, Tune::kExecuteOffsetMs);
        _f.shoutAt = NextOnGrid(now + 1, Tune::kShoutEveryMs, Tune::kShoutOffsetMs);
        _f.leapAt = NextOnGrid(now + 1, Tune::kLeapEveryMs, Tune::kLeapOffsetMs);
        _f.mortalStrikeAt = NextOnGrid(now + 1, Tune::kMortalStrikeEveryMs, 0);
        _f.tributeAt = heroic ? NextOnGrid(now + 1, Tune::kTributeEveryMs, 0) : kNever;

        // MK1: the bar (KT-R PowerMeter on his power field; the playtest checks the boss frame shows it).
        DungeonKit::MeterSpec meter;
        meter.power = POWER_ENERGY;
        meter.max = uint32(Tune::kXpPerLevel);
        meter.wrap = true;
        _meter.Begin(me, meter);
        ShowLevel();

        // MK11: Ohgan (stock: 3 yd west of him at the pull).
        Position const at(me->GetPositionX(), me->GetPositionY() + 3.f, me->GetPositionZ(), me->GetOrientation());
        if (Creature* ohgan = me->SummonCreature(kEntryOhgan, at, TEMPSUMMON_MANUAL_DESPAWN))
            _f.ohgan = ohgan->GetGUID();

        SummonSpirits();
        if (heroic)
        {
            SummonEvilSpirits();
            ArmSpiritRun();
        }

        RefreshDescriptor();
        Log("plan", Acore::StringFormat("gaze_targets={} tributes={} spirits={} evil={} hit_xp={}.{:03d} death_xp={} "
            "time_period={}s enrage_level={}", GazeTargets(Clamped(), 1, heroic), heroic ? TributeCount(Clamped()) : 0,
            SpiritsLeft(), _f.evilSpirits.size(), HitXpMilli(Clamped(), heroic) / Tune::kMilli,
            uint32(HitXpMilli(Clamped(), heroic) % Tune::kMilli), DeathXpMilli(heroic, false) / Tune::kMilli,
            (heroic ? Tune::kHeroicTimePeriodMs : Tune::kTimePeriodMs) / 1000, heroic ? 0 : Tune::kTopLevel));
    }

    void OnFightEnd(DungeonKit::Raid::FightEnd why) override
    {
        bool const died = why == DungeonKit::Raid::FightEnd::Kill;
        // The ghosts first: every runner restored alive where they stand (RB-1).
        _spirits.Disarm(me);
        for (auto const& [guid, h] : _f.ghostSpot)
            if (h)
                Mechanic::Cancel(me, h);
        for (MechanicHandle h : _f.evilZones)
            if (h)
                Mechanic::Cancel(me, h);
        for (MechanicHandle h : _f.tracked)
            if (h)
                Mechanic::Cancel(me, h);
        if (_f.chargeLane)
            Mechanic::Cancel(me, _f.chargeLane);
        _meter.End(me);
        for (uint32 spell : { uint32(SPELL_LEVEL), uint32(SPELL_LEVEL_HEROIC), uint32(SPELL_LEVEL_SIZE),
                 uint32(SPELL_ENRAGE), uint32(SPELL_FRENZY), uint32(SPELL_WHIRLWIND_SPIN) })
            me->RemoveAurasDueToSpell(spell);
        if (me->HasUnitState(UNIT_STATE_CASTING))
            me->InterruptNonMeleeSpells(false);
        _arena.Reset();
        Log("end", Acore::StringFormat("why={} level={} xp={} deaths={} hits={} gazes={} guillotines={} raised={} "
            "caught={} tributes={}/{} spirits_left={}", DungeonKit::Raid::FightEndName(why), _f.level,
            TotalXp() / Tune::kMilli, _f.deaths, _f.hits, _f.gazes, _f.guillotines, _f.raised, _f.caught,
            _f.tributesBeheaded, _f.tributesSent, SpiritsLeft()));
        _f = FightState{};
        ++_serial;
        _queue->fight = _serial;
        _queue->hits.clear();
        _queue->caught.clear();
        // After a wipe he goes back to his ledge and the Speaker stands again (Df-18); the frame despawns the
        // spirits, Ohgan, the Tributes and the evil spirits (his summons).
        _wipeReturn = !died;
    }

    void OnKill(Unit* /*killer*/) override
    {
        AddLoot(RaidBossAI::Heroic() ? kLootListHeroic : kLootListNormal);  // rule 1: the one allowed loot add
    }

    std::string PullDetail() const override
    {
        return Acore::StringFormat("spirits={} gaze_per={} tributes={}", Tune::kSpirits, Tune::kGazePer,
            Heroic() ? TributeCount(Clamped()) : 0);
    }

    std::string KillDetail() const override
    {
        return Acore::StringFormat("level={} xp={} deaths={} hits={} raised={} caught={} ohgan={}", _f.level,
            TotalXp() / Tune::kMilli, _f.deaths, _f.hits, _f.raised, _f.caught, _f.ohganDead ? "dead" : "alive");
    }

    bool ZoneSummon(Creature* summon) const override
    {
        // Ohgan and the Tributes fight; the spirits and the evil spirits never do.
        return summon && (summon->GetEntry() == kEntryOhgan || summon->GetEntry() == NPC_TRIBUTE);
    }

    void OnSummoned(Creature* summon) override
    {
        if (!summon || !InFight())
            return;
        if (summon->GetEntry() == kEntryOhgan)
        {
            ApplyAddHealth(summon, Tune::kOhganHealthPerPlayer * Clamped());
            ShowLevelOn(summon);
            if (Player* t = AssistTankFor(summon))
            {
                summon->GetThreatMgr().AddThreat(t, 1000.f);
                summon->AI()->AttackStart(t);
            }
        }
        else if (summon->GetEntry() == NPC_TRIBUTE)
            ApplyAddHealth(summon, Tune::kTributeHealth);
    }

    void UpdateIdle(uint32 diff) override
    {
        if (_wipeReturn && !me->IsInEvadeMode() && me->IsAlive())
        {
            _wipeReturn = false;
            BackToLedge();
            return;
        }
        // R-W2-A m1: after an instance reload he reset before the Speaker loaded (dead, on its respawn time) and
        // SPECIAL is not restored: look again while he waits, so he is never left immune on the ledge.
        _speakerPollMs += diff;
        if (_speakerPollMs >= Tune::kSpeakerPollMs)
        {
            _speakerPollMs = 0;
            if (_ride == Ride::Waiting && AtLedge() && instance)
            {
                EncounterState const st = instance->GetBossState(kSlot);
                Creature* speaker = ObjectAccessor::GetCreature(*me, instance->GetGuidData(kEntrySpeaker));
                if (SpeakerRespawnDue(true, st == SPECIAL || st == DONE, speaker && !speaker->IsAlive()))
                {
                    speaker->Respawn(true);
                    Log("ledge", "why=poll speaker_respawned=1");
                }
            }
        }
        if (_ride == Ride::Waiting && AtLedge() && instance && instance->GetBossState(kSlot) == SPECIAL)
            StartRide("speaker");
        if ((_ride == Ride::ToEdge || _ride == Ride::Jumping || _ride == Ride::ToSpot)
            && NowMs() >= _rideStartMs + Tune::kRideTimeoutMs)
            FinishRide("timeout", true);
    }

    void MovementInform(uint32 type, uint32 id) override
    {
        if (InFight())
            return;
        if (type == POINT_MOTION_TYPE && id == kRidePointEdge && _ride == Ride::ToEdge)
        {
            _ride = Ride::Jumping;
            Position const land = FloorAt(me, kRideLanding);
            me->GetMotionMaster()->MoveJump(land, Tune::kRideJumpSpeedXY, Tune::kRideJumpSpeedZ, kRidePointLanding);
            Log("ride", "jump");
        }
        else if (type == EFFECT_MOTION_TYPE && id == kRidePointLanding && _ride == Ride::Jumping)
        {
            _ride = Ride::ToSpot;
            me->SetWalk(false);
            me->GetMotionMaster()->MovePoint(kRidePointSpot, PositionOf(kFightSpot));
            Log("ride", "landed");
        }
        else if (type == POINT_MOTION_TYPE && id == kRidePointSpot && _ride == Ride::ToSpot)
            FinishRide("arrived", true);
    }

    void OnBeat() override
    {
        uint32 const now = FightMs();
        DrainQueue();
        CheckLevel("time");
        _meter.Reassert(me);
        ShowLevel();
        if (Creature* ohgan = Ohgan())
            ShowLevelOn(ohgan);
        UpdateHandBack(now);
        UpdateRaises(now);
        UpdateTributes(now);
    }

    void UpdateFight(uint32 diff) override
    {
        if (!_arena.Update(me, diff))
            return;
        uint32 const now = FightMs();
        DrainQueue();
        if (Heroic())
        {
            _spirits.Update(me, diff);
            UpdateEvilSpirits(diff);
        }
        UpdateWatch(diff, now);
        UpdateMarks(now);
        UpdateRaptorLeaps(now);
        UpdateClocks(now);
        UpdateSeq(now);
        if (_f.seq == Seq::None)
            RunJob(now);
        if (_f.seq == Seq::None && !me->HasUnitState(UNIT_STATE_CASTING))
            DoMeleeAttackIfReady();
    }

private:
    // ---- the ledge and the ride (Df-18) -----------------------------------------------------------------------------

    bool AtLedge() const
    {
        return me->GetPositionZ() > kLedgeZ;
    }

    // On the ledge: mounted, out of reach, the Speaker standing (stock Reset, with the instance's Speaker case).
    void OnLedge(char const* why)
    {
        me->Mount(kOhganMountDisplay);
        me->SetImmuneToAll(true);
        _ride = Ride::Waiting;
        bool respawned = false;
        if (instance && instance->GetBossState(kSlot) != SPECIAL && instance->GetBossState(kSlot) != DONE)
            if (Creature* speaker = ObjectAccessor::GetCreature(*me, instance->GetGuidData(kEntrySpeaker)))
                if (!speaker->IsAlive())
                {
                    speaker->Respawn(true);
                    respawned = true;
                }
        Log("ledge", Acore::StringFormat("why={} speaker_respawned={}", why, respawned ? 1 : 0));
    }

    void BackToLedge()
    {
        me->NearTeleportTo(kLedge.x, kLedge.y, kLedge.z, kLedge.o);
        me->SetHomePosition(PositionOf(kLedge));
        OnLedge("wipe");
    }

    void StartRide(char const* why)
    {
        _ride = Ride::ToEdge;
        _rideStartMs = NowMs();
        me->SetWalk(false);
        me->GetMotionMaster()->MovePoint(kRidePointEdge, PositionOf(kRideEdge), FORCED_MOVEMENT_NONE, 0.f, false);
        Log("ride", Acore::StringFormat("start why={}", why));
    }

    // At the fight spot: home there, reachable, and the pull (stock: SetInCombatWithZone 6 s after the walk).
    void FinishRide(char const* why, bool pull)
    {
        if (AtLedge() || _ride != Ride::ToSpot)
            me->NearTeleportTo(kFightSpot.x, kFightSpot.y, kFightSpot.z, me->GetOrientation());
        _ride = Ride::Down;
        me->SetHomePosition(PositionOf(kFightSpot));
        me->SetImmuneToAll(false);
        Log("ride", Acore::StringFormat("down why={}", why));
        if (pull)
            DoZoneInCombat();
    }

    // ---- MK1 experience and levels ----------------------------------------------------------------------------------

    uint64 TotalXp() const
    {
        return TimeXpMilli(FightMs(), Heroic()) + _f.eventXp;
    }

    void GainXp(uint64 milli, char const* why)
    {
        if (!InFight() || !milli)
            return;
        _f.eventXp += milli;
        CheckLevel(why);
    }

    void CheckLevel(char const* why)
    {
        if (!InFight())
            return;
        uint64 const total = TotalXp();
        uint32 const target = LevelFor(total, Heroic());
        while (_f.level < target)
            LevelUp(_f.level + 1, why);
        _meter.Set(me, MeterFor(total, Heroic()));
    }

    void LevelUp(uint32 level, char const* why)
    {
        bool const heroic = Heroic();
        _f.level = level;
        Lesson const lesson = LessonAt(level, heroic);
        bool const fromDeath = std::string(why) == "death";
        Talk(fromDeath ? YELL_DEATHS : YELL_DING);
        if (Creature* jindo = JindoAlive())
            jindo->AI()->Talk(kJindoGrats);
        me->CastSpell(me, SPELL_DING, true);
        if (lesson == Lesson::FullStrength)
        {
            // MK3: "Ding! ... Your deaths feed my strength!" and the enrage.
            if (!fromDeath)
                Talk(YELL_DEATHS);
            _f.enraged = true;
            me->CastSpell(me, SPELL_ENRAGE, true);
        }
        ShowLevel();
        if (Creature* ohgan = Ohgan())
            ShowLevelOn(ohgan);
        if (uint8 const text = LessonText(lesson))
            Talk(text);
        float const pct = DingPct(level, heroic, _f.enraged);
        std::vector<Player*> const players = FightPlayers();
        for (Player* p : players)
            me->CastSpell(p, SPELL_DING_HIT, true);
        LogCycle("level", Acore::StringFormat("level={} why={} lesson={} xp={} ding_pct={:.1f} hit={} growth={:.2f}",
            level, why, LessonName(lesson), TotalXp() / Tune::kMilli, pct, players.size(),
            Growth(level, heroic, _f.enraged)));
        // A lesson that changes a count re-reads the descriptor (nothing today) and the next grid slot.
        if (lesson == Lesson::Whirlwind)
            _f.whirlwindAt = NextOnGrid(FightMs() + 1, Tune::kWhirlwindEveryMs, Tune::kWhirlwindOffsetMs);
        else if (lesson == Lesson::Charge)
            _f.chargeAt = NextOnGrid(FightMs() + 1, Tune::kChargeEveryMs, Tune::kChargeOffsetMs);
        else if (lesson == Lesson::Execute)
            _f.executeAt = NextOnGrid(FightMs() + 1, Tune::kExecuteEveryMs, Tune::kExecuteOffsetMs);
    }

    // The level and size auras (rule 31: reasserted each beat).
    void ShowLevel()
    {
        bool const heroic = Heroic();
        SetStacks(me, heroic ? SPELL_LEVEL_HEROIC : SPELL_LEVEL, LevelStacks(_f.level), me);
        SetStacks(me, SPELL_LEVEL_SIZE, SizeStacks(_f.level), me);
    }

    // MK11: Ohgan gains his master's levels (damage only).
    void ShowLevelOn(Creature* ohgan)
    {
        if (ohgan && ohgan->IsAlive())
            SetStacks(ohgan, Heroic() ? SPELL_LEVEL_HEROIC : SPELL_LEVEL, LevelStacks(_f.level), me);
    }

    Creature* JindoAlive() const
    {
        if (!instance)
            return nullptr;
        Creature* jindo = ObjectAccessor::GetCreature(*me, instance->GetGuidData(DATA_JINDO));
        return jindo && jindo->IsAlive() && jindo->IsAIEnabled ? jindo : nullptr;
    }

    // ---- the players of the fight (rule 14) -------------------------------------------------------------------------

    bool IsGhost(Player const* p) const
    {
        return p && (p->HasAura(SPELL_GHOST) || _f.ghosts.count(p->GetGUID()));
    }

    std::vector<Player*> FightPlayers() const
    {
        std::vector<Player*> out;
        for (auto const& ref : me->GetMap()->GetPlayers())
        {
            Player* p = ref.GetSource();
            if (!p || !p->IsInWorld() || !p->IsAlive() || p->IsGameMaster() || IsGhost(p))
                continue;
            if (!OnPlaza(p->GetPositionX(), p->GetPositionY(), p->GetPositionZ()))
                continue;
            out.push_back(p);
        }
        return out;
    }

    // Rule 17: an arriving add takes the assist tank first (a tank who is not on him), else the nearest player.
    Player* AssistTankFor(Creature* add) const
    {
        Unit const* main = me->GetVictim();
        Player* best = nullptr;
        Player* nearest = nullptr;
        for (Player* p : FightPlayers())
        {
            if (!nearest || add->GetExactDist(p) < add->GetExactDist(nearest))
                nearest = p;
            if (p == main || !p->HasTankSpec())
                continue;
            if (!best || add->GetExactDist(p) < add->GetExactDist(best))
                best = p;
        }
        return best ? best : nearest;
    }

    Creature* Ohgan() const
    {
        if (_f.ohgan.IsEmpty() || _f.ohganDead)
            return nullptr;
        Creature* c = me->GetMap()->GetCreature(_f.ohgan);
        return c && c->IsAlive() ? c : nullptr;
    }

    // ---- the queue (registry callbacks, the damage hook) ------------------------------------------------------------

    uint32 NewCast()
    {
        return _f.nextCast++;
    }

    std::function<void(Unit*)> HitPayer(uint32 cast)
    {
        std::weak_ptr<HitQueue> queue = _queue;
        uint32 const serial = _serial;
        return [queue, serial, cast](Unit* hit)
        {
            if (!hit || !hit->IsPlayer())
                return;
            if (std::shared_ptr<HitQueue> q = queue.lock())
                if (q->fight == serial)
                    q->hits.emplace_back(cast, hit->GetGUID());
        };
    }

    void DrainQueue()
    {
        if (_queue->fight != _serial)
            return;
        std::vector<std::pair<uint32, ObjectGuid>> hits;
        hits.swap(_queue->hits);
        std::vector<ObjectGuid> caught;
        caught.swap(_queue->caught);
        bool const heroic = Heroic();
        for (auto const& [cast, guid] : hits)
        {
            if (!_f.paid[cast].insert(guid).second)
                continue;       // a hit pays once per player per cast
            ++_f.hits;
            GainXp(HitXpMilli(Clamped(), heroic), "hit");
        }
        for (ObjectGuid const& guid : caught)
            if (Player* p = ObjectAccessor::GetPlayer(*me, guid))
                OnCaught(p);
    }

    // ---- the jobs and what he is doing ------------------------------------------------------------------------------

    void QueueJob(Job job, ObjectGuid target = ObjectGuid::Empty)
    {
        for (Pending const& p : _f.jobs)
            if (p.job == job && p.target == target)
                return;
        Pending p;
        p.job = job;
        p.target = target;
        p.since = FightMs();
        _f.jobs.push_back(p);
    }

    void UpdateClocks(uint32 now)
    {
        Kit const kit = KitAt(_f.level, Heroic());
        if (now >= _f.gazeAt)
        {
            QueueJob(Job::Gaze);
            _f.gazeAt = NextOnGrid(now + 1, Tune::kGazeEveryMs, Tune::kGazeOffsetMs);
        }
        if (now >= _f.whirlwindAt)
        {
            if (kit.whirlwind)
                QueueJob(Job::Whirlwind);
            _f.whirlwindAt = NextOnGrid(now + 1, Tune::kWhirlwindEveryMs, Tune::kWhirlwindOffsetMs);
        }
        if (now >= _f.chargeAt)
        {
            if (kit.charge)
                QueueJob(Job::Charge);
            _f.chargeAt = NextOnGrid(now + 1, Tune::kChargeEveryMs, Tune::kChargeOffsetMs);
        }
        if (now >= _f.executeAt)
        {
            if (kit.execute)
                MarkExecute(now);
            _f.executeAt = NextOnGrid(now + 1, Tune::kExecuteEveryMs, Tune::kExecuteOffsetMs);
        }
        if (now >= _f.shoutAt)
        {
            Shout();
            _f.shoutAt = NextOnGrid(now + 1, Tune::kShoutEveryMs, Tune::kShoutOffsetMs);
        }
        if (now >= _f.leapAt)
        {
            StartRaptorLeap(now);
            _f.leapAt = NextOnGrid(now + 1, Tune::kLeapEveryMs, Tune::kLeapOffsetMs);
        }
        if (now >= _f.mortalStrikeAt)
        {
            QueueJob(Job::MortalStrike);
            _f.mortalStrikeAt = NextOnGrid(now + 1, Tune::kMortalStrikeEveryMs, 0);
        }
        if (_f.tributeAt != kNever && now >= _f.tributeAt)
        {
            SendTributes();
            _f.tributeAt = NextOnGrid(now + 1, Tune::kTributeEveryMs, 0);
        }
    }

    // The highest job runs when he is free (rule 23: a slipped job keeps its grid; nothing starves: each kind is
    // queued at most once).
    void RunJob(uint32 now)
    {
        if (_f.jobs.empty() || me->HasUnitState(UNIT_STATE_CASTING))
            return;
        auto it = std::min_element(_f.jobs.begin(), _f.jobs.end(),
            [](Pending const& a, Pending const& b) { return uint8(a.job) < uint8(b.job); });
        Pending const p = *it;
        _f.jobs.erase(it);
        uint32 const slip = now - p.since;
        switch (p.job)
        {
            case Job::ExecuteKill: StartLeap(p.target, Job::ExecuteKill, slip); break;
            case Job::Guillotine: StartLeap(p.target, Job::Guillotine, slip); break;
            case Job::Gaze: StartGaze(now, slip); break;
            case Job::Charge: StartCharge(now, slip); break;
            case Job::Whirlwind: StartWhirlwind(now, false, slip); break;
            case Job::MortalStrike:
                if (Unit* victim = me->GetVictim())
                    DoCast(victim, kStockMortalStrike);
                break;
        }
    }

    void Chase()
    {
        if (Unit* victim = me->GetVictim())
            me->GetMotionMaster()->MoveChase(victim);
    }

    void Hold()
    {
        me->StopMoving();
        me->GetMotionMaster()->MoveIdle();
    }

    void UpdateSeq(uint32 now)
    {
        if (_f.seq == Seq::None || now < _f.seqUntil)
            return;
        switch (_f.seq)
        {
            case Seq::GazeCast:
                _f.seq = Seq::None;
                break;
            case Seq::WhirlWindup:
                _f.seq = Seq::WhirlSpin;
                _f.seqUntil = now + Tune::kWhirlwindSpinMs;
                me->CastSpell(me, SPELL_WHIRLWIND_SPIN, true);
                break;
            case Seq::WhirlSpin:
                me->RemoveAurasDueToSpell(SPELL_WHIRLWIND_SPIN);
                if (_f.landingSpin)
                {
                    _f.landingSpin = false;
                    NextCharge(now);
                }
                else
                {
                    _f.seq = Seq::None;
                    Chase();
                }
                break;
            case Seq::ChargeWarn:
                ChargeNow(now);
                break;
            case Seq::ChargeMove:
                if (_f.spinAfterCharge)
                {
                    _f.landingSpin = true;
                    StartWhirlwind(now, true, 0);
                }
                else
                {
                    _f.seq = Seq::ChargeSettle;
                    _f.seqUntil = now + Tune::kChargeSettleMs;
                }
                break;
            case Seq::ChargeSettle:
                NextCharge(now);
                break;
            case Seq::Leap:
                LeapLands();
                break;
            case Seq::None:
                break;
        }
    }

    // ---- MK5 Threatening Gaze ---------------------------------------------------------------------------------------

    void StartGaze(uint32 now, uint32 slip)
    {
        std::vector<Player*> pool = FightPlayers();
        uint32 const n = std::min<uint32>(GazeTargets(Clamped(), _f.level, Heroic()), uint32(pool.size()));
        if (!n)
            return;
        Acore::Containers::RandomShuffle(pool);
        pool.resize(n);
        _f.watched.clear();
        GuidSet watched;
        bool tank = false;
        bool ohganTank = false;
        Unit const* victim = me->GetVictim();
        Creature* ohgan = Ohgan();
        Unit const* ohganVictim = ohgan ? ohgan->GetVictim() : nullptr;
        std::string names;
        for (Player* p : pool)
        {
            Watch w;
            w.player = p->GetGUID();
            _f.watched.push_back(w);
            watched.insert(p->GetGUID());
            me->AddAura(SPELL_GAZE, p);
            Talk(YELL_WATCH, p);
            Talk(WHISPER_WATCHED, p);
            tank = tank || p == victim;
            ohganTank = ohganTank || p == ohganVictim;
            names += (names.empty() ? "" : ",") + p->GetName();
        }
        me->CastSpell(me, SPELL_GAZE_CAST, kBarCastFlags);
        _f.seq = Seq::GazeCast;
        _f.seqUntil = now + Tune::kGazeCastMs;
        _f.watchFrom = now + Tune::kGazeCastMs + Tune::kGazeGraceMs;
        _f.watchUntil = _f.watchFrom + Tune::kGazeWindowMs;
        _f.gazePollMs = 0;
        // Bots: do nothing but move for the 6 s (BM-Z1 Quiet), and the other tank takes a watched tank's charge.
        Mechanic::Quiet(me, watched, Ms(Tune::kGazeWindowMs), Ms(Tune::kGazeCastMs + Tune::kGazeGraceMs))
            .NoAttack().AllowMove().Tag(TAG_GAZE);
        bool swapped = false;
        if (tank)
            swapped = Mechanic::TauntSwapNow(me);
        if (ohganTank && ohgan)
            swapped = Mechanic::TauntSwapNow(me, ohgan) || swapped;
        ++_f.gazes;
        LogCycle("gaze", Acore::StringFormat("n={} watched={} tank={} ohgan_tank={} swap={} level={} slip={}ms", n,
            names, tank ? 1 : 0, ohganTank ? 1 : 0, swapped ? 1 : 0, _f.level, slip));
    }

    // R-FW M1 (orchestrator ruling: fixed here, no BM change): after a Gaze's taunt swap one tank holds him and Ohgan
    // and the other idles (BM's event-only entries never trade back). Once no watch is open, Ohgan goes back to the
    // other tank by a swap event on Ohgan, so each tank holds one again.
    void UpdateHandBack(uint32 now)
    {
        Creature* ohgan = Ohgan();
        Unit* victim = me->GetVictim();
        bool const same = ohgan && victim && victim->IsPlayer() && ohgan->GetVictim() == victim;
        if (!OhganHandBackDue(!_f.watched.empty(), same, now, _f.handBackAt))
            return;
        _f.handBackAt = now + Tune::kHandBackEveryMs;
        bool const swap = Mechanic::TauntSwapNow(me, ohgan);
        Log("ohgan-hand-back", Acore::StringFormat("tank={} swap_event={}", victim->GetName(), swap ? 1 : 0));
    }

    // The server's judge (humans and stray bots): a cast or a swing inside the window (the PlayerScript adds the
    // instants the poll cannot see).
    void UpdateWatch(uint32 diff, uint32 now)
    {
        if (_f.watched.empty())
            return;
        if (now >= _f.watchUntil)
        {
            _f.watched.clear();
            _f.watchFrom = kNever;
            return;
        }
        if (now < _f.watchFrom)
            return;
        _f.gazePollMs += diff;
        if (_f.gazePollMs < Tune::kGazePollMs)
            return;
        _f.gazePollMs = 0;
        for (Watch const& w : std::vector<Watch>(_f.watched))
        {
            if (w.punished)
                continue;
            Player* p = ObjectAccessor::GetPlayer(*me, w.player);
            if (!p || !p->IsAlive() || IsGhost(p))
                continue;
            if (p->IsNonMeleeSpellCast(false, false, false))
                Acted(p, "casting");
            else if (p->HasUnitState(UNIT_STATE_MELEE_ATTACKING))
                Acted(p, "swinging");
        }
    }

    void Acted(Player* p, std::string const& why)
    {
        for (Watch& w : _f.watched)
        {
            if (w.player != p->GetGUID() || w.punished)
                continue;
            w.punished = true;
            ++_f.guillotines;
            GainXp(GazeXpMilli(Heroic()), "gaze");
            QueueJob(Job::Guillotine, p->GetGUID());
            LogCycle("gaze-broken", Acore::StringFormat("player={} why={} xp={}", p->GetName(), why,
                GazeXpMilli(Heroic()) / Tune::kMilli));
            return;
        }
    }

    // ---- the leaps: the Guillotine (MK5) and the Execute (MK8) ------------------------------------------------------

    void StartLeap(ObjectGuid target, Job job, uint32 slip)
    {
        Player* p = ObjectAccessor::GetPlayer(*me, target);
        if (!p || !p->IsAlive() || IsGhost(p) || !OnPlaza(p->GetPositionX(), p->GetPositionY(), p->GetPositionZ()))
        {
            Log(job == Job::Guillotine ? "guillotine" : "execute", Acore::StringFormat("skipped (gone) slip={}ms",
                slip));
            return;
        }
        float const dist = me->GetExactDist2d(p);
        uint32 const flightMs = std::max<uint32>(Tune::kLeapMinMs, uint32(dist / Tune::kLeapSpeedXY * 1000.f));
        me->GetMotionMaster()->MoveJump(p->GetPositionX(), p->GetPositionY(), p->GetPositionZ(), Tune::kLeapSpeedXY,
            Tune::kLeapSpeedZ);
        _f.seq = Seq::Leap;
        _f.seqUntil = FightMs() + flightMs;
        _f.leapTarget = target;
        _f.leapJob = job;
        Log(job == Job::Guillotine ? "guillotine" : "execute", Acore::StringFormat("leap player={} dist={:.0f} "
            "flight={}ms slip={}ms", p->GetName(), dist, flightMs, slip));
    }

    void LeapLands()
    {
        _f.seq = Seq::None;
        Player* p = ObjectAccessor::GetPlayer(*me, _f.leapTarget);
        bool const heroic = Heroic();
        if (p && p->IsAlive() && !IsGhost(p))
        {
            if (_f.leapJob == Job::Guillotine && !heroic)
            {
                me->CastSpell(p, SPELL_GUILLOTINE, true);
                LogCycle("guillotine", Acore::StringFormat("hit player={} pct={:.0f}", p->GetName(),
                    HitPctFor(SPELL_GUILLOTINE)));
            }
            else
                KillHit(p, _f.leapJob == Job::Guillotine ? "guillotine" : "execute");
        }
        _f.leapTarget.Clear();
        Chase();
    }

    // The Execute and heroic's Guillotine kill (through Unit::DealDamage, so heroic's spirit form catches it); a
    // player immune to physical damage (Divine Shield, Ice Block) lives.
    void KillHit(Player* p, char const* what)
    {
        me->CastSpell(p, SPELL_EXECUTE, true);
        if (p->IsImmunedToDamage(SPELL_SCHOOL_MASK_NORMAL))
        {
            LogCycle(what, Acore::StringFormat("immune player={}", p->GetName()));
            return;
        }
        SpellInfo const* info = sSpellMgr->GetSpellInfo(SPELL_EXECUTE);
        uint32 const health = p->GetHealth();
        Unit::DealDamage(me, p, health, nullptr, SPELL_DIRECT_DAMAGE, SPELL_SCHOOL_MASK_NORMAL, info, false);
        if (std::string(what) == "execute")
            ++_f.executeKills;
        LogCycle(what, Acore::StringFormat("kill player={} health={}", p->GetName(), health));
    }

    // ---- MK8 Execute ------------------------------------------------------------------------------------------------

    bool MarkExecute(uint32 now)
    {
        std::vector<Player*> pool = FightPlayers();
        if (pool.empty())
            return false;
        std::vector<float> pcts;
        pcts.reserve(pool.size());
        for (Player* p : pool)
            pcts.push_back(p->GetHealthPct());
        uint32 const n = ExecuteMarks(Clamped(), _f.level, Heroic());
        std::string names;
        for (std::size_t i : Weakest(pcts, n))
        {
            Player* p = pool[i];
            me->AddAura(SPELL_EXECUTE_MARK, p);
            Mark m;
            m.player = p->GetGUID();
            m.checkAt = now + Tune::kExecuteMarkMs;
            _f.marks.push_back(m);
            ++_f.executeMarks;
            names += Acore::StringFormat("{}{}({:.0f}%)", names.empty() ? "" : ",", p->GetName(), p->GetHealthPct());
        }
        LogCycle("execute-mark", Acore::StringFormat("n={} marked={}", n, names));
        return true;
    }

    void UpdateMarks(uint32 now)
    {
        for (auto it = _f.marks.begin(); it != _f.marks.end();)
        {
            if (now < it->checkAt)
            {
                ++it;
                continue;
            }
            Player* p = ObjectAccessor::GetPlayer(*me, it->player);
            if (p && p->IsAlive() && !IsGhost(p))
            {
                float const pct = p->GetHealthPct();
                p->RemoveAurasDueToSpell(SPELL_EXECUTE_MARK, me->GetGUID());
                if (ExecuteKills(pct))
                    QueueJob(Job::ExecuteKill, p->GetGUID());
                Log("execute-check", Acore::StringFormat("player={} health={:.0f}% kill={}", p->GetName(), pct,
                    ExecuteKills(pct) ? 1 : 0));
            }
            it = _f.marks.erase(it);
        }
    }

    // ---- MK6 Whirlwind ----------------------------------------------------------------------------------------------

    void StartWhirlwind(uint32 now, bool landing, uint32 slip)
    {
        Hold();
        me->CastSpell(me, SPELL_WHIRLWIND_WINDUP, kBarCastFlags);
        float const pct = GrownPct(Tune::kWhirlwindPct, _f.level, Heroic(), _f.enraged);
        MechanicRef ref = Mechanic::Circle(me, me, Tune::kWhirlwindRadiusYd, Ms(Tune::kWhirlwindWindupMs));
        if (ref.IsValid())
        {
            ref.Persistent(Ms(Tune::kWhirlwindSpinMs), Ms(Tune::kWhirlwindTickMs)).Damage(pct).TankDamage(pct)
                .Spell(SPELL_WHIRLWIND_HIT).Eligible(NoGhosts()).OnHit(HitPayer(NewCast()))
                .Tag(landing ? TAG_LANDING_SPIN : TAG_WHIRLWIND);
            Track(ref.Handle());
        }
        _f.seq = Seq::WhirlWindup;
        _f.seqUntil = now + Tune::kWhirlwindWindupMs;
        ++_f.whirlwinds;
        LogCycle(landing ? "landing-spin" : "whirlwind", Acore::StringFormat("pct={:.1f} level={} slip={}ms", pct,
            _f.level, slip));
    }

    // ---- MK7 Charge -------------------------------------------------------------------------------------------------

    void StartCharge(uint32 now, uint32 slip)
    {
        std::vector<Player*> pool = FightPlayers();
        if (pool.empty())
            return;
        std::vector<float> dists;
        dists.reserve(pool.size());
        for (Player* p : pool)
            dists.push_back(me->GetExactDist2d(p));
        Kit const kit = KitAt(_f.level, Heroic());
        _f.chargeTargets.clear();
        std::string names;
        for (std::size_t i : Farthest(dists, kit.charges))
        {
            _f.chargeTargets.push_back(pool[i]->GetGUID());
            names += Acore::StringFormat("{}{}({:.0f})", names.empty() ? "" : ",", pool[i]->GetName(), dists[i]);
        }
        _f.chargeIndex = 0;
        _f.spinAfterCharge = kit.chargeSpin;
        ++_f.charges;
        LogCycle("charge", Acore::StringFormat("targets={} spin={} level={} slip={}ms", names, kit.chargeSpin ? 1 : 0,
            _f.level, slip));
        WarnCharge(now);
    }

    // The lane from him to the current target (the farthest bot aims it off the raid: BM AimOff), 1.5 s.
    void WarnCharge(uint32 now)
    {
        Player* target = _f.chargeIndex < _f.chargeTargets.size()
            ? ObjectAccessor::GetPlayer(*me, _f.chargeTargets[_f.chargeIndex]) : nullptr;
        if (!target || !target->IsAlive() || IsGhost(target))
        {
            EndCharge();
            return;
        }
        Hold();
        me->SetFacingToObject(target);
        float const pct = GrownPct(Tune::kChargePct, _f.level, Heroic(), _f.enraged);
        float const length = std::max(me->GetExactDist2d(target), 5.f);
        BossMechanics::ZoneSpec spec{ BossMechanics::Anchor(me), BossMechanics::Shape::Line(length,
            Tune::kChargeWidthYd), BossMechanics::Anchor(target) };
        BossMechanics::DropSpotRule drop;
        drop.AimOff().Within(PlazaBounds());
        // A second Charge's lane is drawn now and lands with his run (`now` is then a little ahead of the clock).
        uint32 const lead = now > FightMs() ? now - FightMs() : 0;
        MechanicRef ref = Mechanic::Zone(me, spec, Ms(Tune::kChargeWarnMs + lead));
        if (ref.IsValid())
        {
            ref.Damage(pct).TankDamage(pct).Spell(SPELL_CHARGE_HIT).Rider(SPELL_KNOCKDOWN).Eligible(NoGhosts())
                .DropSpot(drop).Within(PlazaBounds()).OnHit(HitPayer(NewCast())).Tag(TAG_CHARGE);
            _f.chargeLane = ref.Handle();
        }
        _f.seq = Seq::ChargeWarn;
        _f.seqUntil = now + Tune::kChargeWarnMs;
        Log("charge-lane", Acore::StringFormat("n={} player={} length={:.0f} pct={:.1f}", _f.chargeIndex + 1,
            target->GetName(), length, pct));
    }

    // The lane lands (the registry); he charges along it to the target's spot.
    void ChargeNow(uint32 now)
    {
        _f.chargeLane = MechanicHandle{};
        Player* target = _f.chargeIndex < _f.chargeTargets.size()
            ? ObjectAccessor::GetPlayer(*me, _f.chargeTargets[_f.chargeIndex]) : nullptr;
        Position dest = target ? target->GetPosition() : me->GetPosition();
        if (!OnPlaza(dest.GetPositionX(), dest.GetPositionY(), dest.GetPositionZ()))
            dest = me->GetPosition();
        float const dist = me->GetExactDist2d(dest.GetPositionX(), dest.GetPositionY());
        me->CastSpell(me, SPELL_CHARGE_LOOK, true);
        me->GetMotionMaster()->MoveCharge(dest.GetPositionX(), dest.GetPositionY(), dest.GetPositionZ(),
            Tune::kChargeSpeed);
        _f.chargeDest = dest;
        _f.seq = Seq::ChargeMove;
        _f.seqUntil = now + uint32(dist / Tune::kChargeSpeed * 1000.f) + 200;
    }

    // After a landing (and its spin): the second Charge (heroic level 7), else back to his tank.
    void NextCharge(uint32 now)
    {
        ++_f.chargeIndex;
        if (_f.chargeIndex < _f.chargeTargets.size())
        {
            _f.seq = Seq::None;
            WarnCharge(now + Tune::kSecondChargeGapMs);
            return;
        }
        EndCharge();
    }

    void EndCharge()
    {
        _f.chargeTargets.clear();
        _f.chargeIndex = 0;
        _f.landingSpin = false;
        _f.seq = Seq::None;
        Chase();
    }

    // ---- MK9 Warlord's Shout ----------------------------------------------------------------------------------------

    void Shout()
    {
        std::vector<Player*> const players = FightPlayers();
        me->CastSpell(me, SPELL_SHOUT, true);
        for (Player* p : players)
            me->CastSpell(p, SPELL_SHOUT_HIT, true);
        ++_f.shouts;
        LogCycle("shout", Acore::StringFormat("hit={} pct={:.1f} level={}", players.size(),
            ShoutPct(_f.level, Heroic(), _f.enraged), _f.level));
    }

    // ---- MK12 Raptor's Leap -----------------------------------------------------------------------------------------

    bool StartRaptorLeap(uint32 now)
    {
        Creature* ohgan = Ohgan();
        if (!ohgan)
            return false;
        std::vector<Player*> const pool = FightPlayers();
        if (pool.empty())
            return false;
        Player* p = Acore::Containers::SelectRandomContainerElement(pool);
        Position const at = p->GetPosition();
        float const pct = GrownPct(Tune::kLeapPct, _f.level, Heroic(), _f.enraged);
        MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(at), Tune::kLeapRadiusYd, Ms(Tune::kLeapWarnMs));
        if (ref.IsValid())
        {
            ref.Damage(pct).TankDamage(pct).Spell(SPELL_LEAP_HIT).Eligible(NoGhosts()).OnHit(HitPayer(NewCast()))
                .Tag(TAG_LEAP);
            if (Heroic())
                ref.Rider(SPELL_LEAP_BLEED);
            Track(ref.Handle());
        }
        RaptorLeap l;
        l.at = at;
        l.landAt = now + Tune::kLeapWarnMs;
        l.jumpAt = l.landAt > Tune::kLeapJumpLeadMs ? l.landAt - Tune::kLeapJumpLeadMs : now;
        _f.raptorLeaps.push_back(l);
        ++_f.leaps;
        LogCycle("raptor-leap", Acore::StringFormat("player={} pct={:.1f} bleed={}", p->GetName(), pct,
            Heroic() ? 1 : 0));
        return true;
    }

    void UpdateRaptorLeaps(uint32 now)
    {
        Creature* ohgan = Ohgan();
        for (auto it = _f.raptorLeaps.begin(); it != _f.raptorLeaps.end();)
        {
            if (!it->jumped && now >= it->jumpAt && ohgan)
            {
                it->jumped = true;
                ohgan->CastSpell(ohgan, SPELL_LEAP_LOOK, true);
                ohgan->GetMotionMaster()->MoveJump(it->at, Tune::kLeapSpeedXY, Tune::kLeapSpeedZ);
            }
            if (now >= it->landAt + 500)
            {
                if (ohgan)
                    if (Unit* victim = ohgan->GetVictim())
                        ohgan->GetMotionMaster()->MoveChase(victim);
                it = _f.raptorLeaps.erase(it);
            }
            else
                ++it;
        }
    }

    // ---- MK4 the chained spirits ------------------------------------------------------------------------------------

    void SummonSpirits()
    {
        for (std::size_t i = 0; i < kSpiritCount; ++i)
        {
            Position const at = FloorAt(me, kSpiritSpots[i]);
            if (Creature* s = me->SummonCreature(kEntryChainedSpirit, at, TEMPSUMMON_MANUAL_DESPAWN))
                _f.spirits[i] = s->GetGUID();
            else
                _f.spent[i] = true;     // never there: never counted
        }
    }

    uint32 SpiritsLeft() const
    {
        uint32 n = 0;
        for (std::size_t i = 0; i < kSpiritCount; ++i)
            n += _f.spent[i] ? 0 : 1;
        return n;
    }

    uint32 Reserved() const
    {
        uint32 n = 0;
        for (std::size_t i = 0; i < kSpiritCount; ++i)
            n += _f.reserved[i] ? 1 : 0;
        return n;
    }

    Creature* Spirit(std::size_t i) const
    {
        return i < kSpiritCount && !_f.spirits[i].IsEmpty() ? me->GetMap()->GetCreature(_f.spirits[i]) : nullptr;
    }

    std::optional<std::size_t> SpiritIndex(ObjectGuid guid) const
    {
        for (std::size_t i = 0; i < kSpiritCount; ++i)
            if (_f.spirits[i] == guid)
                return i;
        return std::nullopt;
    }

    // The spent mask the picks read: spent or reserved by a raise on its way.
    std::array<bool, kSpiritCount> Unavailable() const
    {
        std::array<bool, kSpiritCount> out{};
        for (std::size_t i = 0; i < kSpiritCount; ++i)
            out[i] = _f.spent[i] || _f.reserved[i];
        return out;
    }

    // Normal: the nearest unspent spirit flies to the dead and raises them 5 s after the death.
    void SendSpirit(Player* dead)
    {
        std::optional<std::size_t> const i = NearestUnspent(Unavailable(), dead->GetPositionX(), dead->GetPositionY());
        if (!i)
        {
            Log("spirit", Acore::StringFormat("none player={} (a death)", dead->GetName()));
            return;
        }
        _f.reserved[*i] = true;
        Raise r;
        r.player = dead->GetGUID();
        r.spirit = *i;
        r.at = FightMs() + Tune::kRaiseDelayMs;
        r.corpse = dead->GetPosition();
        _f.raises.push_back(r);
        if (Creature* s = Spirit(*i))
        {
            float const dist = s->GetExactDist(&r.corpse);
            float const rate = std::clamp(dist / (Tune::kSpiritFlightMs / 1000.f) / 7.f, 1.f,
                Tune::kSpiritMaxSpeedRate);
            s->SetSpeed(MOVE_RUN, rate);
            s->SetWalk(false);
            s->GetMotionMaster()->MovePoint(0, r.corpse, FORCED_MOVEMENT_NONE, 0.f, false);
        }
        Log("spirit", Acore::StringFormat("sent spirit={} player={} raise_in={}s", *i, dead->GetName(),
            Tune::kRaiseDelayMs / 1000));
    }

    void UpdateRaises(uint32 now)
    {
        for (auto it = _f.raises.begin(); it != _f.raises.end();)
        {
            if (now < it->at)
            {
                ++it;
                continue;
            }
            Raise const r = *it;
            it = _f.raises.erase(it);
            _f.reserved[r.spirit] = false;
            Player* p = ObjectAccessor::GetPlayer(*me, r.player);
            if (!p || p->GetMap() != me->GetMap() || p->IsAlive())
            {
                // A battle resurrection (or a release) came first: the spirit is saved, the experience is not.
                if (Creature* s = Spirit(r.spirit))
                    s->GetMotionMaster()->MovePoint(0, FloorAt(me, kSpiritSpots[r.spirit]), FORCED_MOVEMENT_NONE,
                        0.f, false);
                Log("spirit", Acore::StringFormat("saved spirit={} (alive or gone)", r.spirit));
                continue;
            }
            p->ResurrectPlayer(1.0f);
            p->SpawnCorpseBones();
            if (p->GetExactDist(&r.corpse) > 5.f)
                p->NearTeleportTo(r.corpse.GetPositionX(), r.corpse.GetPositionY(), r.corpse.GetPositionZ(),
                    p->GetOrientation());
            SpendSpirit(r.spirit, p);
        }
    }

    // A spirit gives itself for `p`: the look, the emote with the count, gone.
    void SpendSpirit(std::size_t i, Player* p)
    {
        if (i >= kSpiritCount || _f.spent[i])
            return;
        _f.spent[i] = true;
        _f.reserved[i] = false;
        ++_f.raised;
        Creature* s = Spirit(i);
        if (s)
        {
            s->CastSpell(p, SPELL_REVIVE_LOOK, true);
            s->CastSpell(s, SPELL_SPIRIT_SPENT, true);
            s->DespawnOrUnsummon(1s);
        }
        MapEmote(s ? static_cast<WorldObject*>(s) : static_cast<WorldObject*>(me),
            Acore::StringFormat("A chained spirit gives itself for {}. {} remain.", p->GetName(), SpiritsLeft()));
        LogCycle("raise", Acore::StringFormat("player={} spirit={} left={}", p->GetName(), i, SpiritsLeft()));
    }

    // ---- MK14 (H) the spirit run ------------------------------------------------------------------------------------

    std::vector<ObjectGuid> UnspentSpiritGuids() const
    {
        std::vector<ObjectGuid> out;
        for (std::size_t i = 0; i < kSpiritCount; ++i)
            if (!_f.spent[i] && !_f.spirits[i].IsEmpty())
                out.push_back(_f.spirits[i]);
        return out;
    }

    void ArmSpiritRun()
    {
        DungeonKit::SpiritFormSpec spec;
        spec.dungeon = kLogDungeon;
        spec.key = kKey;
        spec.ghostAura = SPELL_GHOST;
        spec.displayId = kGhostDisplay;
        spec.entry = FloorAt(me, kRoomEntry);
        spec.entry.SetOrientation(spec.entry.GetAbsoluteAngle(kFightSpot.x, kFightSpot.y));
        spec.raiseRadiusYd = Tune::kRaiseRadiusYd;
        spec.maxGhostMs = Tune::kMaxGhostMs;
        std::weak_ptr<HitQueue> queue = _queue;
        uint32 const serial = _serial;
        // Only the fight's players are caught (rule 14); a death off the plaza is a death.
        _spirits.canCatch = [this](Player* p)
        {
            return InFight() && p && OnPlaza(p->GetPositionX(), p->GetPositionY(), p->GetPositionZ());
        };
        // Inside the damage call: queue only (RB-19).
        _spirits.onCaught = [queue, serial](Player* p)
        {
            if (std::shared_ptr<HitQueue> q = queue.lock())
                if (q->fight == serial && p)
                    q->caught.push_back(p->GetGUID());
        };
        _spirits.onRaised = [this](Player* p, Creature* spirit) { OnRaised(p, spirit); };
        _spirits.onExpired = [this](Player* p)
        {
            if (p)
                Log("ghost", Acore::StringFormat("expired player={} after={}s", p->GetName(),
                    Tune::kMaxGhostMs / 1000));
        };
        _spirits.Arm(me, spec, UnspentSpiritGuids());
    }

    // A caught player (drained from the queue): the death pays, the fight's marks come off, a Spot at a spirit.
    void OnCaught(Player* p)
    {
        if (!InFight() || !_spirits.IsGhost(p->GetGUID()))
            return;
        _f.ghosts.insert(p->GetGUID());
        bool const bled = p->HasAura(SPELL_LEAP_BLEED);
        for (uint32 spell : { uint32(SPELL_GAZE), uint32(SPELL_EXECUTE_MARK), uint32(SPELL_KNOCKDOWN),
                 uint32(SPELL_LEAP_BLEED), uint32(kStockMortalStrike) })
            p->RemoveAurasDueToSpell(spell);
        ++_f.deaths;
        ++_f.caught;
        GainXp(DeathXpMilli(true, bled), "death");
        AimGhost(p);
        LogCycle("ghost", Acore::StringFormat("caught player={} bled={} xp={} ghosts={} free={}", p->GetName(),
            bled ? 1 : 0, DeathXpMilli(true, bled) / Tune::kMilli, _f.ghosts.size(), _spirits.Free()));
    }

    // The bots' run: a Spot at the first unspent spirit by the walk no other ghost is headed for (else any).
    void AimGhost(Player* p)
    {
        auto it = _f.ghostSpot.find(p->GetGUID());
        if (it != _f.ghostSpot.end())
        {
            if (it->second)
                Mechanic::Cancel(me, it->second);
            _f.ghostSpot.erase(it);
        }
        std::array<bool, kSpiritCount> taken = Unavailable();
        for (auto const& [g, i] : _f.ghostTarget)
            if (g != p->GetGUID() && i < kSpiritCount)
                taken[i] = true;
        std::optional<std::size_t> i = FirstUnspent(taken);
        if (!i)
            i = FirstUnspent(Unavailable());
        if (!i)
        {
            _f.ghostTarget.erase(p->GetGUID());
            return;
        }
        _f.ghostTarget[p->GetGUID()] = *i;
        Creature* s = Spirit(*i);
        Position const at = s ? s->GetPosition() : FloorAt(me, kSpiritSpots[*i]);
        std::unordered_map<ObjectGuid, Position> spots;
        spots[p->GetGUID()] = at;
        MechanicRef ref = Mechanic::Spot(me, spots, Ms(Tune::kMaxGhostMs), Tune::kSpotRadiusYd);
        if (ref.IsValid())
        {
            ref.Tag(TAG_SPIRIT_RUN);
            _f.ghostSpot[p->GetGUID()] = ref.Handle();
        }
    }

    void DropGhost(ObjectGuid guid, char const* why)
    {
        auto it = _f.ghostSpot.find(guid);
        if (it != _f.ghostSpot.end())
        {
            if (it->second)
                Mechanic::Cancel(me, it->second);
            _f.ghostSpot.erase(it);
        }
        _f.ghostTarget.erase(guid);
        _f.insideEvil.erase(guid);
        Log("ghost", Acore::StringFormat("dropped guid={} why={}", guid.ToString(), why));
    }

    void OnRaised(Player* p, Creature* spirit)
    {
        if (!p || !spirit)
            return;
        ObjectGuid const guid = p->GetGUID();
        _f.ghosts.erase(guid);
        DropGhost(guid, "raised");
        std::optional<std::size_t> const i = SpiritIndex(spirit->GetGUID());
        if (i)
            SpendSpirit(*i, p);
        // Every ghost headed for that spirit turns to another.
        std::vector<ObjectGuid> retarget;
        for (auto const& [g, idx] : _f.ghostTarget)
            if (i && idx == *i)
                retarget.push_back(g);
        for (ObjectGuid const& g : retarget)
            if (Player* other = ObjectAccessor::GetPlayer(*me, g))
                AimGhost(other);
    }

    void SummonEvilSpirits()
    {
        for (std::size_t i = 0; i < kEvilSpiritCount; ++i)
        {
            Position const at = FloorAt(me, kEvilSpiritSpots[i]);
            Creature* e = me->SummonCreature(NPC_EVIL_SPIRIT, at, TEMPSUMMON_MANUAL_DESPAWN);
            if (!e)
                continue;
            e->SetHomePosition(at);
            e->CastSpell(e, SPELL_EVIL_SPIRIT_LOOK, true);
            e->GetMotionMaster()->MoveRandom(Tune::kEvilWanderYd);
            _f.evilSpirits.push_back(e->GetGUID());
            // The ghosts' hazard (bots path round it; a telegraph for everyone). The touch is the script's judge.
            MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(e), Tune::kEvilRadiusYd, Ms(0));
            if (ref.IsValid())
            {
                ref.Persistent(Ms(Tune::kEvilZoneLifeMs), Ms(0)).Eligible(GhostsOnly())
                    .Color(BossMechanics::Color::Red).Tag(TAG_EVIL_SPIRIT);
                _f.evilZones.push_back(ref.Handle());
            }
        }
    }

    // A ghost that touches an evil spirit is stunned 3 s, once per touch.
    void UpdateEvilSpirits(uint32 diff)
    {
        _f.evilPollMs += diff;
        if (_f.evilPollMs < DungeonKit::SpiritForm::kPollMs)
            return;
        _f.evilPollMs = 0;
        if (_f.ghosts.empty())
            return;
        std::vector<Creature*> evil;
        for (ObjectGuid const& g : _f.evilSpirits)
            if (Creature* e = me->GetMap()->GetCreature(g))
                evil.push_back(e);
        for (ObjectGuid const& g : std::set<ObjectGuid>(_f.ghosts))
        {
            Player* p = ObjectAccessor::GetPlayer(*me, g);
            if (!p)
                continue;
            bool touching = false;
            for (Creature* e : evil)
                if (p->GetExactDist2d(e) <= Tune::kEvilRadiusYd
                    && std::fabs(p->GetPositionZ() - e->GetPositionZ()) <= 5.f)
                    touching = true;
            if (!touching)
            {
                _f.insideEvil.erase(g);
                continue;
            }
            if (!_f.insideEvil.insert(g).second)
                continue;
            me->AddAura(SPELL_GHOST_STUN, p);
            ++_f.stuns;
            Log("evil-spirit", Acore::StringFormat("stun player={} {}s", p->GetName(), Tune::kGhostStunMs / 1000));
        }
    }

    // ---- MK13 (H) the Tributes --------------------------------------------------------------------------------------

    void SendTributes()
    {
        uint32 const n = TributeCount(Clamped());
        Talk(YELL_TRIBUTE);
        uint32 made = 0;
        for (uint32 i = 0; i < n; ++i)
        {
            Point3 const& spot = kTributeSpots[_f.tributeSpot % kTributeSpotCount];
            ++_f.tributeSpot;
            Position const at = FloorAt(me, spot);
            Creature* t = me->SummonCreature(NPC_TRIBUTE, at, TEMPSUMMON_MANUAL_DESPAWN);
            if (!t)
                continue;
            Tribute tr;
            tr.guid = t->GetGUID();
            _f.tributes.push_back(tr);
            ++made;
        }
        _f.tributesSent += made;
        LogCycle("tribute", Acore::StringFormat("n={} made={} health={}", n, made,
            DungeonKit::Raid::ScaledPerPlayer(Tune::kTributeHealth, HealthScalePct())));
    }

    void UpdateTributes(uint32 now)
    {
        for (auto it = _f.tributes.begin(); it != _f.tributes.end();)
        {
            Creature* t = me->GetMap()->GetCreature(it->guid);
            if (!t || !t->IsAlive())
            {
                it = _f.tributes.erase(it);
                continue;
            }
            if (it->beheadAt != kNever && now >= it->beheadAt)
            {
                me->CastSpell(t, SPELL_BEHEAD, true);
                Unit::Kill(me, t);
                Talk(EMOTE_TRIBUTE);
                ++_f.tributesBeheaded;
                GainXp(TributeXpMilli(), "tribute");
                LogCycle("tribute-beheaded", Acore::StringFormat("xp={} beheaded={}", TributeXpMilli() / Tune::kMilli,
                    _f.tributesBeheaded));
                it = _f.tributes.erase(it);
                continue;
            }
            ++it;
        }
    }

    // ---- descriptor -------------------------------------------------------------------------------------------------

    void Track(MechanicHandle handle)
    {
        if (handle)
            _f.tracked.push_back(handle);
    }

    void RefreshDescriptor()
    {
        BossMechanics::Descriptor d;
        // MK13 (H): the Tributes die first.
        d.targets.emplace_back(uint32(NPC_TRIBUTE), int8(5), BossMechanics::Who::Dps);
        // MK11: the off tank holds Ohgan; the damage dealers leave him (a player may still kill him).
        d.targets.emplace_back(kEntryOhgan, int8(2), BossMechanics::Who::AssistTank);
        d.ignores.push_back(BossMechanics::IgnoreEntry(kEntryOhgan).For(BossMechanics::Who::Dps));
        // MK5: the event swap when a tank is watched (on him and on Ohgan); 0 = events only.
        d.tauntSwaps.emplace_back(uint32(kEntry), uint32(0), uint8(0));
        d.tauntSwaps.emplace_back(kEntryOhgan, uint32(0), uint8(0));
        // MK8: the healers carry the Execute mark above 50%.
        d.healUntil.emplace_back(uint32(SPELL_EXECUTE_MARK), Tune::kExecuteHealUntilPct);
        Mechanic::Describe(me, std::move(d));
    }

    FightState _f;
    std::shared_ptr<HitQueue> _queue;
    uint32 _serial = 0;
    DungeonKit::ArenaGuard _arena;
    DungeonKit::PowerMeter _meter;
    DungeonKit::SpiritForm _spirits;
    Ride _ride = Ride::Waiting;
    uint64 _rideStartMs = 0;
    bool _wipeReturn = false;
    uint32 _speakerPollMs = 0;
};

// ---- Ohgan (npc_zg_mandokir_ohgan; stock 14988, rebound behind BIND_WAVE_2) -----------------------------------------

struct npc_zg_mandokir_ohgan : public ScriptedAI
{
    explicit npc_zg_mandokir_ohgan(Creature* creature) : ScriptedAI(creature) { }

    void Reset() override
    {
        _sunderMs = urand(Tune::kSunderMinMs, Tune::kSunderMaxMs);
        _thrashMs = urand(Tune::kThrashMinMs, Tune::kThrashMaxMs);
    }

    void JustDied(Unit* /*killer*/) override
    {
        if (boss_mandokir_rework* boss = boss_mandokir_rework::InInstanceOf(me))
            boss->OhganDied(me);
    }

    void UpdateAI(uint32 diff) override
    {
        if (!UpdateVictim())
            return;
        // A leap in the air: no swing until he lands (the boss re-chases him).
        if (me->GetMotionMaster()->GetCurrentMovementGeneratorType() == EFFECT_MOTION_TYPE)
            return;
        if (_sunderMs <= diff)
        {
            DoCastVictim(kStockSunderArmor);
            _sunderMs = urand(Tune::kSunderMinMs, Tune::kSunderMaxMs);
        }
        else
            _sunderMs -= diff;
        if (_thrashMs <= diff)
        {
            DoCastSelf(kStockThrash);
            _thrashMs = urand(Tune::kThrashMinMs, Tune::kThrashMaxMs);
        }
        else
            _thrashMs -= diff;
        DoMeleeAttackIfReady();
    }

private:
    uint32 _sunderMs = Tune::kSunderMinMs;
    uint32 _thrashMs = Tune::kThrashMinMs;
};

// ---- the Tributes (npc_zg_mandokir_tribute; heroic) -----------------------------------------------------------------

struct npc_zg_mandokir_tribute : public ScriptedAI
{
    explicit npc_zg_mandokir_tribute(Creature* creature) : ScriptedAI(creature)
    {
        me->SetReactState(REACT_PASSIVE);
    }

    void Reset() override
    {
        _moveMs = 0;
        _kneeling = false;
    }

    void AttackStart(Unit* /*who*/) override { }

    void UpdateAI(uint32 diff) override
    {
        if (_kneeling)
            return;
        if (_moveMs > diff)
        {
            _moveMs -= diff;
            return;
        }
        _moveMs = 1000;
        boss_mandokir_rework* boss = boss_mandokir_rework::InInstanceOf(me);
        Creature* mandokir = boss ? boss->Self() : nullptr;
        if (!mandokir)
            return;
        if (me->GetExactDist2d(mandokir) <= Tune::kTributeReachYd)
        {
            _kneeling = true;
            me->StopMoving();
            me->GetMotionMaster()->MoveIdle();
            me->SetStandState(UNIT_STAND_STATE_KNEEL);
            boss->TributeArrived(me);
            return;
        }
        // Slows, roots and stuns hold them (the engine's movement).
        me->SetWalk(false);
        float const angle = mandokir->GetAbsoluteAngle(me);
        Position const to(mandokir->GetPositionX() + std::cos(angle) * 2.f,
            mandokir->GetPositionY() + std::sin(angle) * 2.f, mandokir->GetPositionZ());
        me->GetMotionMaster()->MovePoint(0, to);
    }

private:
    uint32 _moveMs = 0;
    bool _kneeling = false;
};

// ---- spell scripts --------------------------------------------------------------------------------------------------

// His percent hits (the Ding, the Shout, the normal Guillotine): the level-1 percent grown by his levels, of the
// reference row (the tank row on his tank; rule 2).
class spell_zg_mandokir_hit : public SpellScript
{
    PrepareSpellScript(spell_zg_mandokir_hit);

    void SetDamage(SpellEffIndex /*effIndex*/)
    {
        Unit* caster = GetCaster();
        Unit* target = GetHitUnit();
        boss_mandokir_rework* ai = boss_mandokir_rework::Of(caster);
        SetEffectValue(ai && target ? int32(DungeonKit::RefFlatOn(caster, target, ai->HitPctFor(GetSpellInfo()->Id)))
            : 0);
    }

    void Register() override
    {
        OnEffectLaunchTarget += SpellEffectFn(spell_zg_mandokir_hit::SetDamage, EFFECT_0, SPELL_EFFECT_SCHOOL_DAMAGE);
    }
};

// Deaths (normal spirits, the experience) and a watched player's instant casts (MK5).
class zg_mandokir_playerscript : public PlayerScript
{
public:
    zg_mandokir_playerscript()
        : PlayerScript("zg_mandokir_playerscript", { PLAYERHOOK_ON_PLAYER_JUST_DIED, PLAYERHOOK_ON_SPELL_CAST })
    {
    }

    void OnPlayerJustDied(Player* player) override
    {
        if (!player || !player->IsInWorld() || player->GetMapId() != kMapZulGurub)
            return;
        if (boss_mandokir_rework* boss = boss_mandokir_rework::InInstanceOf(player))
            boss->PlayerDied(player);
    }

    void OnPlayerSpellCast(Player* player, Spell* spell, bool /*skipCheck*/) override
    {
        if (!player || !spell || !player->IsInWorld() || player->GetMapId() != kMapZulGurub)
            return;
        if (!player->HasAura(SPELL_GAZE))
            return;
        if (boss_mandokir_rework* boss = boss_mandokir_rework::InInstanceOf(player))
            boss->PlayerCast(player, spell);
    }
};

// ---- `.dbtest zg mandokir <subcommand>` -----------------------------------------------------------------------------

namespace
{
    boss_mandokir_rework* FindAI(ChatHandler* handler)
    {
        Creature* boss = ZgTest::FindBoss(handler, kEntry);
        boss_mandokir_rework* ai = boss_mandokir_rework::Of(boss);
        if (boss && !ai)
            handler->SendErrorMessage("mandokir: not on boss_mandokir_rework");
        return ai;
    }

    bool FireMech(ChatHandler* handler, bool (boss_mandokir_rework::*fire)(), char const* what)
    {
        boss_mandokir_rework* ai = FindAI(handler);
        if (!ai)
            return false;
        if (!(ai->*fire)())
        {
            handler->SendErrorMessage("mandokir {}: refused (not fighting, the wrong difficulty or nobody to target)",
                what);
            return false;
        }
        handler->PSendSysMessage("mandokir {}: fired", what);
        return true;
    }

    bool HandleInfo(ChatHandler* handler)
    {
        return ZgTest::ShowBossInfo(handler, kEntry, kSlot);
    }

    bool HandleState(ChatHandler* handler)
    {
        boss_mandokir_rework* ai = FindAI(handler);
        if (!ai)
            return false;
        ai->PrintState(handler);
        return true;
    }

    bool HandleGaze(ChatHandler* handler) { return FireMech(handler, &boss_mandokir_rework::TestGaze, "gaze"); }
    bool HandleWhirlwind(ChatHandler* handler)
    {
        return FireMech(handler, &boss_mandokir_rework::TestWhirlwind, "whirlwind");
    }
    bool HandleCharge(ChatHandler* handler) { return FireMech(handler, &boss_mandokir_rework::TestCharge, "charge"); }
    bool HandleExecute(ChatHandler* handler)
    {
        return FireMech(handler, &boss_mandokir_rework::TestExecute, "execute");
    }
    bool HandleShout(ChatHandler* handler) { return FireMech(handler, &boss_mandokir_rework::TestShout, "shout"); }
    bool HandleLeap(ChatHandler* handler) { return FireMech(handler, &boss_mandokir_rework::TestLeap, "leap"); }
    bool HandleTribute(ChatHandler* handler)
    {
        return FireMech(handler, &boss_mandokir_rework::TestTribute, "tribute");
    }
    bool HandleRide(ChatHandler* handler) { return FireMech(handler, &boss_mandokir_rework::TestRide, "ride"); }

    // `xp <n>`: n experience now (a level up and its lessons when it crosses 100).
    bool HandleXp(ChatHandler* handler, int32 xp)
    {
        boss_mandokir_rework* ai = FindAI(handler);
        if (!ai)
            return false;
        if (!ai->TestXp(xp))
        {
            handler->SendErrorMessage("mandokir xp: refused (not fighting, or n <= 0)");
            return false;
        }
        handler->PSendSysMessage("mandokir xp: +{}, level {}", xp, ai->Level());
        return true;
    }

    ChatCommandTable const& MandokirTestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info", HandleInfo, SEC_GAMEMASTER, Console::No },
            { "state", HandleState, SEC_GAMEMASTER, Console::No },
            { "xp", HandleXp, SEC_GAMEMASTER, Console::No },
            { "gaze", HandleGaze, SEC_GAMEMASTER, Console::No },
            { "whirlwind", HandleWhirlwind, SEC_GAMEMASTER, Console::No },
            { "charge", HandleCharge, SEC_GAMEMASTER, Console::No },
            { "execute", HandleExecute, SEC_GAMEMASTER, Console::No },
            { "shout", HandleShout, SEC_GAMEMASTER, Console::No },
            { "leap", HandleLeap, SEC_GAMEMASTER, Console::No },
            { "tribute", HandleTribute, SEC_GAMEMASTER, Console::No },
            { "ride", HandleRide, SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_mandokir_rework()
{
    if (kWave2Bound)
        RegisterDungeonReworkCreatureAI(boss_mandokir_rework, ZulGurubRework::kInstanceScriptName);
    if (kWave2Bound)
        RegisterDungeonReworkCreatureAI(npc_zg_mandokir_ohgan, ZulGurubRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_zg_mandokir_tribute, ZulGurubRework::kInstanceScriptName);
    RegisterSpellScript(spell_zg_mandokir_hit);
    new zg_mandokir_playerscript();
    ZgTest::RegisterBoss(kKey, MandokirTestCommands());
}
