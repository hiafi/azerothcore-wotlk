/*
 * mod-dungeon-bosses, Uldaman D3: Ironaya (7228), the end of section 1, normal and heroic. Build spec: SP 784-1065
 * (IR0-IR6, Build spec 991, Hard mode trigger 948-964), rulings 15, 16 and 36; handoff section 3.5 row D3, rules 1-47
 * and the kick and dispel table, sections 3.6, 3.7, 3.8 (her chamber), 3.9 row 4, 3.10, s7 #10 A, #11 A, #13 B, #14 A,
 * #26 (e) and (f) A, #27 A, section 10. Her SmartAI (Arcing Smash, Knock Away, War Stomp) is dropped by the S0 rev; the
 * Keystone keeps its stock event but row 6 (s7 #13 B: she stays and fights in her chamber), says her line 0 and frees
 * her; the instance frees her again after a reload. Bound by apps/dbc-tools source/npcs/uldaman/ironaya.py; numbers in
 * IronayaLogic.h and MakersLightsLogic.h, health in UldamanRework.h Health; texts in rev_ironaya_uldaman.sql.
 *
 *   IR0        Arcing Smash at her victim every 6-10 s (first 7-9 s): the stock 8374 on normal; on heroic a copy, 10%
 *              of the tank row (rule 16). Knock Away 10101 and War Stomp 11876 are retired.
 *   IR1        Infusion of the Makers (MakersLights::InfusionFrame): 1 s after the pull every fight player is Holy or
 *              Arcane, 2 and 3, the tank and the healer apart; reshuffled with emote 4 after every Judgment.
 *   IR2        Hammer of the Makers (MakersLights::MakersHammer): every 20 s (heroic 15 s), first at 10 s, a 3 s bar,
 *              alternating colors (heroic both colors from the second hammer, on two players 16 yd apart when it can),
 *              at a random player's spot, tank included: its color splits 75% / 100%, the other color inside takes
 *              40% / 45% and Weakened, nobody of its color inside: 25% / 40% to everyone. Paused during Judgment.
 *   IR3        Judgment every 45 s (heroic 40 s), first at 30 s: yell 3, the Shield of the Makers (10,500 / 37,333
 *              absorb, s3.6), a 12 s channel, four runes beside the pillars (5 yd, heroic 4 yd; Holy on one diagonal,
 *              Arcane on the other, s7 #26 e), one registry Stack per rune for its carriers (s7 #11 A). At 3 s Judgment
 *              falls: a player inside a rune of their color is Sanctified; everyone else is turned to stone 2 s and
 *              takes 35% / 45% and Weakened, then 8% / 12% every 2 s until the shield breaks or the channel ends.
 *              Broken: the channel stops, Exposed 6 s (+25%). Finished with the shield up: Wrath of the Makers, 40% /
 *              60% to everyone. Then the colors reshuffle.
 *   IR4        Makers' Brand every 15 s, first at 6 s: a Magic debuff on a random player, tank included, 5% / 8% every
 *              2 s for 12 s; dispelled: gone; expired: the player's color flips until the next reshuffle (s7 #26 f).
 *   IR5        Heroic, Wrath of Light every 12 s: a 2 s bar at a random player (a registry Spread of 8 yd for the
 *              bots), then the bolt jumps to the nearest player within 8 yd, up to 4 times, 30% each and Weakened; it
 *              takes its first target's color and a player of the other color takes 60% (ruling 36). Never within 6 s
 *              of a hammer's start nor running into the next; not during Judgment (a switch).
 *   IR6        Heroic, the Keeper's Conduit 301220: with every shield it rises 12 yd from her on the floor (emote 5),
 *              16,000 health, still and harmless; the shield's end sinks it. Killed while the shield holds, by a human
 *              call (humans dealt it 10% of its health, a human kept it targeted 3 s, or a human group's skull is on
 *              it at death: rule 45, ruling 16), and then the shield broken (SP "kill the Conduit, then break the
 *              shield"), it sets the instance's Conduit latch (yell 6); the instance commits the hard mode flag at her
 *              death (s3.7, s7 #14 A). Once latched, no Conduit rises again (ruling 16 "once"). Bots leave it alone
 *              unless a human targets or skulls it: the descriptor's conditional ignore (s7 #11 A, F23).
 *   Death      yell 7. The instance commits the latch, latches the Keystone, and the Finder's section 1 ends here.
 *
 * Every firing logs one INFO line "uldaman-build ironaya <mechanic> ..."; `.dbtest uldaman ironaya <mechanic>` fires
 * one (hammer, judgment, brand, wrath, smash, reshuffle) and `state` prints the fight.
 *
 * No stock code is mirrored.
 */

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "Group.h"
#include "InstanceScript.h"
#include "IronayaLogic.h"
#include "MakersLights.h"
#include "Map.h"
#include "MechanicDescriptor.h"
#include "MechanicWeakened.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "ScriptedCreature.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include "UldamanKit.h"
#include "UldamanRework.h"
#include "UldamanTestCommand.h"
#include "WorldSession.h"
#include <algorithm>
#include <array>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

using namespace Acore::ChatCommands;
using namespace UldamanRework;
using namespace UldamanIronaya;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;
using MakersLights::Color;

namespace
{
    char constexpr kKey[] = "ironaya";

    // The Conduit tells her it died: SetData(kDataConduitDied, 1 = a human call, 0 = not).
    uint32 constexpr kDataConduitDied = 1;

    enum IronayaTestActions : int32
    {
        ACTION_TEST_HAMMER = 1,
        ACTION_TEST_JUDGMENT,
        ACTION_TEST_BRAND,
        ACTION_TEST_WRATH,
        ACTION_TEST_SMASH,
        ACTION_TEST_RESHUFFLE,
    };

    enum IronayaTestData : uint32
    {
        DATA_TEST_ENGAGED = 100,
    };

    Milliseconds Ms(uint32 ms)
    {
        return Milliseconds(ms);
    }

    void LogIr(char const* mechanic, std::string const& detail = {})
    {
        DungeonKit::LogMechanic(kLogDungeon, kKey, mechanic, detail);
    }

    bool Counts(Player const* player)
    {
        return player && player->IsInWorld() && player->IsAlive() && !player->IsGameMaster();
    }

    // Rule 34, rule 45: bots never arm the hard mode. A playerbot session is built without a socket (mod-playerbots
    // creates every bot's WorldSession with a null socket): a session with no open socket is a bot (the Gnomeregan
    // console's rule).
    bool IsBotPlayer(Player const* player)
    {
        WorldSession* session = player ? player->GetSession() : nullptr;
        return !session || session->IsSocketClosed();
    }

    // IR6: what a human does to the Conduit (ruling 16's tools): targets it (the "attack" command needs it targeted),
    // or marks it with the skull of a human's group (the icon the bots read first). Reads the unit's map only (the
    // descriptor's Custom condition: no captures).
    struct HumanMarks
    {
        bool targeted = false;
        bool skull = false;
    };

    HumanMarks HumanMarksOn(Unit const* conduit)
    {
        HumanMarks out;
        if (!conduit || !conduit->IsInWorld())
            return out;
        ObjectGuid const guid = conduit->GetGUID();
        for (auto const& ref : conduit->GetMap()->GetPlayers())
        {
            Player* p = ref.GetSource();
            if (!p || !p->IsInWorld() || IsBotPlayer(p))
                continue;
            if (p->GetTarget() == guid)
                out.targeted = true;
            if (Group const* group = p->GetGroup())
                if (group->GetTargetIcon(kSkullIcon) == guid)
                    out.skull = true;
        }
        return out;
    }

    // The bots' ignore lifts while a human targets the Conduit or a human group's skull is on it. Whether its kill
    // counts for the hard mode is stricter (HumanCallCounts, at its death).
    bool HumanCalled(Unit const* conduit)
    {
        HumanMarks const m = HumanMarksOn(conduit);
        return m.targeted || m.skull;
    }

    void Hit(Creature* owner, Unit* target, uint32 spellId, float pct)
    {
        if (!owner || !target)
            return;
        int32 const amount = int32(DungeonKit::RefFlatOn(owner, target, pct));
        if (amount > 0)
            owner->CastCustomSpell(target, spellId, &amount, nullptr, nullptr, true);
    }
}

// Ironaya 7228
struct boss_ironaya_rework : public BossAI
{
    explicit boss_ironaya_rework(Creature* creature)
        : BossAI(creature, BOSS_IRONAYA), _arena(IronayaArena(), LeashOptions(kKey)), _room(IronayaArena()),
        _bounds(IronayaFloorBounds())
    {
    }

    void Reset() override
    {
        Cleanup("reset");
        _Reset();
    }

    void JustEngagedWith(Unit* who) override
    {
        BossAI::JustEngagedWith(who);
        if (!me->IsEngaged())
            return;     // BossAI evaded

        Cleanup("pull");    // a `.dbtest` mechanic out of combat may have left something behind
        _heroic = DungeonKit::IsHeroicMap(me);
        _engaged = true;
        _now = 0;
        _assignAt = Tune::kInfusionAssignDelayMs;
        _smashAt = urand(Tune::kSmashFirstMinMs, Tune::kSmashFirstMaxMs);
        _hammerAt = Tune::kHammerFirstMs(_heroic);
        _judgmentAt = Tune::kJudgmentFirstMs(_heroic);
        _brandAt = Tune::kBrandFirstMs;
        _wrathAt = Tune::kWrathFirstMs;
        _firstColor = urand(0, 1) ? Color::Holy : Color::Arcane;

        MakersLights::InfusionSpec infusion;
        infusion.reshuffleText = EMOTE_RESHUFFLE;
        infusion.bossKey = kKey;
        _colors = MakersLights::MakeInfusionFrame(me, infusion);
        MakersLights::HammerSpec hammer;
        hammer.castSpell = SPELL_HAMMER_BAR;
        hammer.castMs = Tune::kHammerCastMs;
        hammer.radius = Tune::kHammerRadiusYd;
        hammer.soakPct = Tune::kHammerSoakPct(_heroic);
        hammer.otherColorPct = Tune::kHammerOtherColorPct(_heroic);
        hammer.unsoakedPct = Tune::kHammerUnsoakedPct(_heroic);
        hammer.weakenOtherColor = true;
        hammer.holyText = EMOTE_HAMMER_HOLY;
        hammer.arcaneText = EMOTE_HAMMER_ARCANE;
        hammer.bossKey = kKey;
        hammer.within = _bounds;
        _hammer = MakersLights::MakeMakersHammer(me, *_colors, hammer);

        BossMechanics::EncounterOptions options;
        options.bossStateId = BOSS_IRONAYA;
        Mechanic::BeginEncounter(me, options);
        Describe();
        _arena.Engage(me);
        OnBossPull(me, kKey);
        LogIr("engage", Acore::StringFormat("heroic={} who={} first-color={}", _heroic ? 1 : 0,
            who ? who->GetName() : "-", MakersLights::ColorName(_firstColor)));
    }

    void EnterEvadeMode(EvadeReason why) override
    {
        LogIr("evade", Acore::StringFormat("reason={} judgments={} hammers={}", uint32(why), _judgments, _hammerIndex));
        Cleanup("evade");
        BossAI::EnterEvadeMode(why);
    }

    void JustDied(Unit* killer) override
    {
        Talk(YELL_DEATH);
        LogIr("death", Acore::StringFormat("killer={} hammers={} judgments={} broken={} finished={} brands={} "
            "flips={} wraths={} conduits={} latch={}", killer ? killer->GetName() : "-", _hammerIndex, _judgments,
            _shieldsBroken, _judgmentsFinished, _brandsCast, _brandFlips, _wraths, _conduitsKilled,
            instance ? instance->GetData(DATA_CONDUIT_LATCH) : 0));
        BossAI::JustDied(killer);   // slot 2 DONE: the instance commits the Conduit latch (s3.7)
        Cleanup("death");
    }

    // IR5: the bar finished: the bolt lands and jumps.
    void OnSpellCast(SpellInfo const* spell) override
    {
        if (spell && spell->Id == SPELL_WRATH_OF_LIGHT && _wrathCasting)
            ResolveWrath("cast");
    }

    // IR5: anything that ended the bar (it cannot be kicked: InterruptFlags 0) ends the Spread with it (rule 15).
    void OnSpellFailed(SpellInfo const* spell) override
    {
        if (!spell || spell->Id != SPELL_WRATH_OF_LIGHT || !_wrathCasting)
            return;
        LogIr("wrath-stopped", Acore::StringFormat("target={}", _wrathTargetName));
        EndWrath();
    }

    void SetData(uint32 id, uint32 value) override
    {
        if (id == kDataConduitDied)
            OnConduitDied(value != 0);
    }

    uint32 GetData(uint32 id) const override
    {
        if (id == DATA_TEST_ENGAGED)
            return _engaged ? 1 : 0;
        return 0;
    }

    void DoAction(int32 action) override
    {
        if (!_engaged)
            return;
        switch (action)
        {
            case ACTION_TEST_HAMMER:
                _hammerAt = _now;
                break;
            case ACTION_TEST_JUDGMENT:
                _judgmentAt = _now;
                break;
            case ACTION_TEST_BRAND:
                _brandAt = _now;
                break;
            case ACTION_TEST_WRATH:
                _wrathAt = _now;
                _lastHammerAt = 0;
                _hadHammer = false;
                break;
            case ACTION_TEST_SMASH:
                _smashAt = _now;
                break;
            case ACTION_TEST_RESHUFFLE:
                if (_colors)
                    _colors->Reshuffle(FightPlayers(false));
                break;
            default:
                break;
        }
    }

    // `.dbtest uldaman ironaya state`.
    std::string DescribeState() const
    {
        return Acore::StringFormat("engaged={} heroic={} now={} | hammer in {} judgment in {} brand in {} wrath in {} "
            "smash in {} | judgment running={} fallen={} shield={} spared={} judged={} conduit={} | brands={} | {} "
            "| {} | hammers={} judgments={} broken={} finished={} wraths={} conduits={}", _engaged ? 1 : 0,
            _heroic ? 1 : 0, _now, Until(_hammerAt), Until(_judgmentAt), Until(_brandAt),
            _heroic ? Until(_wrathAt) : -1, Until(_smashAt), _j.running ? 1 : 0, _j.fallen ? 1 : 0,
            _j.shieldUp ? 1 : 0, _j.spared.size(), _j.judged.size(), _j.conduit.IsEmpty() ? "-" : "up", _brands.size(),
            _colors ? _colors->Describe() : std::string("infusion -"),
            _hammer ? _hammer->Describe() : std::string("hammer -"), _hammerIndex, _judgments, _shieldsBroken,
            _judgmentsFinished, _wraths, _conduitsKilled);
    }

    void UpdateAI(uint32 diff) override
    {
        UldamanRework::NoAssist(me);    // rule 29, LESSONS L1: every tick, before UpdateVictim
        if (!UpdateVictim())
            return;
        if (!_arena.Update(me, diff))
            return;     // off her arena, or nobody on it for 10 s: evading
        if (!_engaged)
            return;

        // The fight clock, the colors, the hammers and the brands move every tick, cast or not (L8).
        _now += diff;
        if (_colors)
            _colors->Update(diff);
        if (_hammer)
            _hammer->Update(diff);
        if (!_assigned && _now >= _assignAt)
            AssignColors();
        UpdateBrands();
        if (_now >= _brandAt)
            CastBrand(nullptr);

        if (_j.running)
        {
            UpdateJudgment();
            return;     // the channel is hers: nothing else starts
        }
        CheckWrathBar();
        if (me->HasUnitState(UNIT_STATE_CASTING))
            return;

        if (JudgmentDue() && StartJudgment())
            return;
        if (HammerMayStart(_now, _hammerAt, _judgmentAt, _j.running) && StartHammers())
            return;
        if (_heroic && WrathMayStart(_now, _wrathAt, _hadHammer, _lastHammerAt, _hammerAt, _j.running)
            && _now + Tune::kWrathCastMs + Tune::kWrathHammerGapMs <= _judgmentAt && StartWrath(nullptr))
            return;
        if (_now >= _smashAt)
            Smash();
        DoMeleeAttackIfReady();
    }

private:
    // ---- picks (rule 5: her chamber's box and her floor; s7 #24 A: the tank included) ------------------------------

    // The players of her fight: alive, not GMs, in combat with her, on her floor; `inRoom` also keeps them in her
    // arena (every random pick does: a corpse runner is never picked).
    std::vector<Player*> FightPlayers(bool inRoom) const
    {
        std::vector<Player*> out;
        for (auto const& ref : me->GetMap()->GetPlayers())
        {
            Player* player = ref.GetSource();
            if (!Counts(player) || !me->IsInCombatWith(player) || !UldamanRework::SameFloor(me, player))
                continue;
            if (inRoom && !_room.Contains(DungeonKit::PlaneOf(player), player->GetPositionZ()))
                continue;
            out.push_back(player);
        }
        return out;
    }

    Player* RandomPlayer(std::vector<Player*> const& pool) const
    {
        return pool.empty() ? nullptr : pool[urand(0, uint32(pool.size() - 1))];
    }

    int32 Until(uint32 at) const
    {
        return int32(at) - int32(_now);
    }

    void Describe()
    {
        BossMechanics::Descriptor d;
        d.dispels.emplace_back(uint32(SPELL_MAKERS_BRAND), 2);
        // IR6 (s7 #11 A, F23, rule 45): bots leave the Conduit alone unless a human calls it (the skull or "attack"
        // with it targeted); there is no target entry, so the skull still outranks nothing of hers.
        d.ignores.push_back(BossMechanics::IgnoreEntry(NPC_KEEPERS_CONDUIT, BossMechanics::Condition::Custom(
            [](Unit const* unit) { return !HumanCalled(unit); })));
        Mechanic::Describe(me, std::move(d));
    }

    // ---- IR1 --------------------------------------------------------------------------------------------------------

    void AssignColors()
    {
        _assigned = true;
        if (_colors)
            _colors->Assign(FightPlayers(false));
    }

    // ---- IR0 Arcing Smash -------------------------------------------------------------------------------------------

    void Smash()
    {
        Unit* victim = me->GetVictim();
        _smashAt = _now + urand(Tune::kSmashMinMs, Tune::kSmashMaxMs);
        if (!victim || !me->IsWithinMeleeRange(victim))
            return;
        if (_heroic)
        {
            int32 const amount = int32(DungeonKit::RefFlat(me, Tune::kSmashHeroicTankPct, true));
            me->CastCustomSpell(victim, SPELL_ARCING_SMASH_HEROIC, &amount, nullptr, nullptr, true);
        }
        else
            me->CastSpell(victim, SPELL_ARCING_SMASH_STOCK, true);
    }

    // ---- IR2 Hammer of the Makers ----------------------------------------------------------------------------------

    bool StartHammers()
    {
        std::vector<Player*> const pool = FightPlayers(true);
        Player* first = RandomPlayer(pool);
        if (!first || !_hammer)
        {
            _hammerAt = _now + Tune::kBarRetryMs;
            return false;
        }
        uint32 const count = HammersAt(_heroic, _hammerIndex);
        Color const color = count == 2 ? Color::Holy : HammerColor(_firstColor, _hammerIndex);
        if (!_hammer->Cast(color, first))
        {
            _hammerAt = _now + Tune::kBarRetryMs;   // rule 15: a refused bar is retried
            return false;
        }
        if (count == 2)
        {
            // The second color on another player, kPairApartYd from the first when one stands there.
            std::vector<Player*> apart;
            std::vector<Player*> others;
            for (Player* p : pool)
            {
                if (p == first)
                    continue;
                others.push_back(p);
                if (p->GetExactDist2d(first) >= Tune::kPairApartYd)
                    apart.push_back(p);
            }
            Player* second = RandomPlayer(apart.empty() ? others : apart);
            _hammer->Cast(Color::Arcane, second ? second : first);
        }
        ++_hammerIndex;
        _hadHammer = true;
        _lastHammerAt = _now;
        _hammerAt = NextDue(_hammerAt, Tune::kHammerEveryMs(_heroic), _now);
        return true;
    }

    // ---- IR3 Judgment -----------------------------------------------------------------------------------------------

    struct JudgmentState
    {
        bool running = false;
        bool fallen = false;
        bool shieldUp = false;
        uint32 startedAt = 0;
        uint32 nextPulseAt = 0;
        float radius = 0.f;
        std::array<Rune, 4> runes{};
        std::array<ObjectGuid, 4> stalkers{};
        std::vector<MechanicHandle> stacks;
        GuidSet spared;
        GuidSet judged;
        ObjectGuid conduit;
        bool conduitDown = false;
        bool conduitPending = false;    // a Conduit kill that counted: the latch waits for this shield's break
    };

    bool JudgmentDue()
    {
        if (_now < _judgmentAt)
            return false;
        bool const busy = (_hammer && _hammer->Casting()) || _wrathCasting;
        if (busy && _now < _judgmentAt + Tune::kJudgmentMaxWaitMs)
            return false;   // a hammer or a bolt in flight lands first (RB-17: bounded)
        return true;
    }

    bool StartJudgment()
    {
        SpellCastResult const result = me->CastSpell(me, SPELL_JUDGMENT, false);
        if (result != SPELL_CAST_OK)
        {
            _judgmentAt = _now + Tune::kBarRetryMs;     // rule 15
            LogIr("judgment-refused", Acore::StringFormat("result={}", uint32(result)));
            return false;
        }
        ++_judgments;
        _judgmentAt = NextDue(_judgmentAt, Tune::kJudgmentEveryMs(_heroic), _now);
        Talk(YELL_JUDGMENT);

        _j = JudgmentState();
        _j.running = true;
        _j.startedAt = _now;
        _j.radius = Tune::kRuneRadiusYd(_heroic);
        bool const holyFirst = Tune::kRuneDiagonalRolled ? urand(0, 1) == 0 : true;
        _j.runes = RunesFor(_heroic, holyFirst);

        int32 const absorb = int32(Health::kShieldOfTheMakers(_heroic));
        me->CastCustomSpell(me, SPELL_SHIELD, &absorb, nullptr, nullptr, true);
        _j.shieldUp = me->HasAura(SPELL_SHIELD);
        if (!_j.shieldUp)
            LogIr("shield-failed", Acore::StringFormat("absorb={}", absorb));

        SpawnRunes();
        RegisterRuneStacks();
        // Ruling 16: "once in the fight": no Conduit rises once this pull set the latch.
        if (_heroic && !(instance && instance->GetData(DATA_CONDUIT_LATCH)))
            RaiseConduit();
        LogIr("judgment", Acore::StringFormat("n={} holy-diagonal={} radius={:.0f} shield={} conduit={}", _judgments,
            holyFirst ? "0-3" : "1-2", _j.radius, absorb, _j.conduit.IsEmpty() ? "-" : "up"));
        return true;
    }

    void SpawnRunes()
    {
        for (std::size_t i = 0; i < _j.runes.size(); ++i)
        {
            Rune const& r = _j.runes[i];
            Position const at(r.center.x, r.center.y, kChamberFloorZ, 0.f);
            TempSummon* stalker = me->GetMap()->SummonCreature(NPC_RUNE_STALKER, at, nullptr,
                Tune::kJudgmentChannelMs + 2000);
            if (!stalker)
                continue;
            stalker->SetReactState(REACT_PASSIVE);
            stalker->SetDisplayId(MakersLights::DiscDisplayOf(r.color), MakersLights::DiscScale(_j.radius));
            stalker->CastSpell(me, SPELL_JUDGMENT_BEAM, true);
            _j.stalkers[i] = stalker->GetGUID();
        }
    }

    // s7 #11 A, F19: one Stack per rune, its carriers the players the script sends there (the nearer rune of their
    // color); a rune nobody is sent to has no Stack (an empty carrier set would mean everyone). The color is the one
    // the player will have at the fall (ColorAtFall: a Brand running out before it has flipped them; RB-36, rule 11).
    // Called at the channel's start and again when such a Brand is dispelled before the fall (the flip is off).
    void RegisterRuneStacks()
    {
        for (MechanicHandle const& h : _j.stacks)
            Mechanic::Cancel(me, h);
        _j.stacks.clear();
        uint32 const fallAt = _j.startedAt + Tune::kJudgmentFallMs;
        uint32 const leftMs = fallAt > _now ? fallAt - _now : 0;
        if (!leftMs)
            return;
        std::vector<Player*> const players = FightPlayers(false);
        std::vector<RunePlayer> picks;
        uint32 predicted = 0;
        for (Player* p : players)
        {
            Color const now = _colors ? _colors->ColorOf(p) : Color::None;
            auto const brand = _brands.find(p->GetGUID());
            bool const branded = brand != _brands.end();
            Color const atFall = ColorAtFall(now, branded, branded ? brand->second.expireAt : 0, fallAt);
            if (atFall != now)
                ++predicted;
            picks.push_back({ DungeonKit::PlaneOf(p), atFall });
        }
        std::vector<int> const runeOf = AssignRunes(picks, _j.runes);
        std::string detail = Acore::StringFormat(" flips-at-fall={}", predicted);
        for (std::size_t r = 0; r < _j.runes.size(); ++r)
        {
            BossMechanics::Eligibility carriers;
            carriers.playersOnly = true;
            for (std::size_t p = 0; p < players.size(); ++p)
                if (runeOf[p] == int(r))
                    carriers.carriers.insert(players[p]->GetGUID());
            detail += Acore::StringFormat(" r{}:{}:{}", r, MakersLights::ColorName(_j.runes[r].color),
                carriers.carriers.size());
            if (carriers.carriers.empty())
                continue;
            Position const at(_j.runes[r].center.x, _j.runes[r].center.y, kChamberFloorZ, 0.f);
            MechanicRef ref = Mechanic::Stack(me, at, _j.radius, Ms(leftMs));
            if (!ref.IsValid())
                continue;
            ref.Eligible(carriers).Color(MarkerColorOf(_j.runes[r].color)).Within(_bounds)
                .ZTolerance(kSameFloorYd).Tag(TAG_RUNE);
            _j.stacks.push_back(ref.Handle());
        }
        LogIr("runes", Acore::StringFormat("carriers{}", detail));
    }

    static BossMechanics::Color MarkerColorOf(Color c)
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

    void RaiseConduit()
    {
        std::optional<Vec2> const spot = ConduitSpot(DungeonKit::PlaneOf(me), _j.runes, _j.radius);
        Vec2 const at = spot ? *spot : kIronayaChamberMiddle.XY();
        Position const pos(at.x, at.y, kChamberFloorZ, DungeonKit::BearingTo(at, DungeonKit::PlaneOf(me)));
        TempSummon* conduit = me->SummonCreature(NPC_KEEPERS_CONDUIT, pos, TEMPSUMMON_TIMED_DESPAWN,
            Tune::kJudgmentChannelMs + 3000);
        if (!conduit)
        {
            LogIr("conduit-failed");
            return;
        }
        _j.conduit = conduit->GetGUID();
        Talk(EMOTE_CONDUIT);
        LogIr("conduit", Acore::StringFormat("at=({:.1f}, {:.1f}) from-her={:.1f} fallback={}", at.x, at.y,
            DungeonKit::Distance(at, DungeonKit::PlaneOf(me)), spot ? 0 : 1));
    }

    void UpdateJudgment()
    {
        uint32 const elapsed = _now - _j.startedAt;
        if (_j.shieldUp && !me->HasAura(SPELL_SHIELD))
        {
            EndJudgment(true);
            return;
        }
        if (!_j.fallen && elapsed >= Tune::kJudgmentFallMs)
            Fall();
        if (_j.fallen && _now >= _j.nextPulseAt)
            Pulse();
        if (elapsed >= Tune::kJudgmentChannelMs)
            EndJudgment(false);
    }

    // At 3 s: the spare rule (RB-36: the Stack's carriers stand in a rune of their color; any rune of one's own color
    // spares).
    void Fall()
    {
        // A Brand due to run out within the margin ends now, before the judging (ColorAtFall's promise). Judged
        // against the fall time the carriers were predicted with, not this (possibly late) tick (RF-1 n1).
        uint32 const fallAt = _j.startedAt + Tune::kJudgmentFallMs;
        for (auto it = _brands.begin(); it != _brands.end();)
        {
            Player* p = ObjectAccessor::GetPlayer(*me, it->first);
            if (Counts(p) && BrandDueBy(it->second.expireAt, fallAt))
            {
                FinishBrandTicks(p, it->second);
                p->RemoveAurasDueToSpell(SPELL_MAKERS_BRAND, me->GetGUID());
                ExpireBrand(p, "at-fall");
                it = _brands.erase(it);
                continue;
            }
            ++it;
        }
        _j.fallen = true;
        _j.nextPulseAt = _now + Tune::kStonePulseMs;
        std::string spared;
        std::string judged;
        for (Player* p : FightPlayers(false))
        {
            Color const color = _colors ? _colors->ColorOf(p) : Color::None;
            if (Spared(_j.runes, _j.radius, color, DungeonKit::PlaneOf(p), p->GetPositionZ()))
            {
                me->AddAura(SPELL_SANCTIFIED, p);
                _j.spared.insert(p->GetGUID());
                spared += Acore::StringFormat(" {}", p->GetName());
                continue;
            }
            me->CastSpell(p, SPELL_JUDGED, true);
            Hit(me, p, SPELL_JUDGMENT_HIT, Tune::kJudgedPct(_heroic));
            BossMechanics::Weakened::AddStack(p);
            _j.judged.insert(p->GetGUID());
            judged += Acore::StringFormat(" {}:{}", p->GetName(), MakersLights::ColorName(color));
        }
        LogIr("judgment-fall", Acore::StringFormat("spared={}{} judged={}{}", _j.spared.size(), spared,
            _j.judged.size(), judged));
    }

    void Pulse()
    {
        _j.nextPulseAt += Tune::kStonePulseMs;
        uint32 struck = 0;
        for (ObjectGuid const& guid : _j.judged)
            if (Player* p = ObjectAccessor::GetPlayer(*me, guid))
                if (Counts(p) && me->IsInCombatWith(p))
                {
                    Hit(me, p, SPELL_STONE_PULSE, Tune::kStonePulsePct(_heroic));
                    ++struck;
                }
        LogIr("stone-pulse", Acore::StringFormat("struck={} at={}ms", struck, _now - _j.startedAt));
    }

    void EndJudgment(bool broken)
    {
        uint32 const elapsed = _now - _j.startedAt;
        _j.shieldUp = false;
        if (broken)
        {
            ++_shieldsBroken;
            me->InterruptSpell(CURRENT_CHANNELED_SPELL);
            me->CastSpell(me, SPELL_EXPOSED, true);
            LogIr("shield-broken", Acore::StringFormat("at={}ms fallen={} conduit-down={}", elapsed, _j.fallen ? 1 : 0,
                _j.conduitDown ? 1 : 0));
        }
        else
        {
            ++_judgmentsFinished;
            me->RemoveAurasDueToSpell(SPELL_SHIELD);
            std::vector<Player*> const everyone = FightPlayers(false);
            for (Player* p : everyone)
                Hit(me, p, SPELL_WRATH_OF_THE_MAKERS, Tune::kWrathOfTheMakersPct(_heroic));
            LogIr("wrath-of-the-makers", Acore::StringFormat("struck={} conduit-down={}", everyone.size(),
                _j.conduitDown ? 1 : 0));
        }
        CommitConduit(broken);
        DropJudgment();
        if (_colors)
            _colors->Reshuffle(FightPlayers(false));
        _hammerAt = std::max(_hammerAt, _now + Tune::kHammerAfterJudgmentMs);
        _wrathAt = std::max(_wrathAt, _now + Tune::kWrathCastMs);
    }

    // Everything the Judgment put out (RB-1): the runes, their Stacks, the Conduit (it sinks), Sanctified, the shield.
    void DropJudgment()
    {
        for (MechanicHandle const& h : _j.stacks)
            Mechanic::Cancel(me, h);
        for (ObjectGuid const& g : _j.stalkers)
            if (!g.IsEmpty())
                if (Creature* stalker = me->GetMap()->GetCreature(g))
                    stalker->DespawnOrUnsummon();
        if (!_j.conduit.IsEmpty())
            if (Creature* conduit = me->GetMap()->GetCreature(_j.conduit))
                if (conduit->IsAlive())
                {
                    conduit->DespawnOrUnsummon();
                    LogIr("conduit-sinks");
                }
        for (auto const& ref : me->GetMap()->GetPlayers())
            if (Player* p = ref.GetSource())
                p->RemoveAurasDueToSpell(SPELL_SANCTIFIED, me->GetGUID());
        me->RemoveAurasDueToSpell(SPELL_SHIELD);
        if (me->FindCurrentSpellBySpellId(SPELL_JUDGMENT))
            me->InterruptSpell(CURRENT_CHANNELED_SPELL);
        _j = JudgmentState();
    }

    // ---- IR6 the Keeper's Conduit (heroic) --------------------------------------------------------------------------

    // SP "Hard mode trigger": kill the Conduit, then break the shield. A kill that counts is pending for this
    // Judgment; CommitConduit sets the latch at the shield's break (the instance commits it at her death).
    void OnConduitDied(bool humanCall)
    {
        ++_conduitsKilled;
        bool const shieldHolds = _j.running && _j.shieldUp && me->HasAura(SPELL_SHIELD);
        _j.conduitDown = true;
        bool const counts = ConduitKillCounts(_heroic, shieldHolds, humanCall) && instance;
        _j.conduitPending = counts;
        LogIr("conduit-killed", Acore::StringFormat("counts={} heroic={} shield={} human={}{}", counts ? 1 : 0,
            _heroic ? 1 : 0, shieldHolds ? 1 : 0, humanCall ? 1 : 0, counts ? " (pending: break the shield)" : ""));
    }

    // The Judgment ends: a pending Conduit kill sets the latch only if the shield was broken (yell 6, SP "Done: the
    // Conduit's death line warns the Keeper"); Wrath of the Makers at the channel's end wastes it.
    void CommitConduit(bool broken)
    {
        if (!_j.conduitPending)
            return;
        _j.conduitPending = false;
        if (!ConduitCommits(true, broken) || !instance)
        {
            LogIr("conduit-wasted", "the shield held to the channel's end");
            return;
        }
        bool const before = instance->GetData(DATA_CONDUIT_LATCH) != 0;
        instance->SetData(DATA_CONDUIT_LATCH, 1);
        bool const latched = instance->GetData(DATA_CONDUIT_LATCH) != 0;
        if (latched && !before)
            Talk(YELL_CONDUIT_KILLED);
        LogIr("conduit-latch", Acore::StringFormat("latch={} (committed at her death)", latched ? 1 : 0));
    }

    // ---- IR4 Makers' Brand -----------------------------------------------------------------------------------------

    struct Brand
    {
        uint32 expireAt = 0;
        uint32 nextTickAt = 0;
    };

    void CastBrand(Player* forced)
    {
        _brandAt = NextDue(_brandAt, Tune::kBrandEveryMs, _now);
        std::vector<Player*> pool;
        for (Player* p : FightPlayers(true))
            if (!_brands.count(p->GetGUID()))
                pool.push_back(p);
        Player* target = forced ? forced : RandomPlayer(pool);
        if (!target)
            return;
        me->CastSpell(target, SPELL_MAKERS_BRAND, true);
        if (!target->HasAura(SPELL_MAKERS_BRAND, me->GetGUID()))
        {
            LogIr("brand-refused", Acore::StringFormat("target={}", target->GetName()));
            return;
        }
        ++_brandsCast;
        _brands[target->GetGUID()] = { _now + Tune::kBrandMs, _now + Tune::kBrandTickMs };
        LogIr("brand", Acore::StringFormat("target={} color={}", target->GetName(),
            MakersLights::ColorName(_colors ? _colors->ColorOf(target) : Color::None)));
    }

    void UpdateBrands()
    {
        for (auto it = _brands.begin(); it != _brands.end();)
        {
            Player* p = ObjectAccessor::GetPlayer(*me, it->first);
            if (!Counts(p))
            {
                it = _brands.erase(it);
                continue;
            }
            Brand& b = it->second;
            BrandEnd const state = BrandState(p->HasAura(SPELL_MAKERS_BRAND, me->GetGUID()), _now, b.expireAt);
            if (state != BrandEnd::Dispelled && _now >= b.nextTickAt && b.nextTickAt <= b.expireAt)
            {
                Hit(me, p, SPELL_MAKERS_BRAND_TICK, Tune::kBrandTickPct(_heroic));
                b.nextTickAt += Tune::kBrandTickMs;
            }
            if (state == BrandEnd::Running)
            {
                ++it;
                continue;
            }
            bool rerun = false;
            if (state == BrandEnd::Expired)
                ExpireBrand(p, "ran-out");
            else
            {
                // A flip the rune carriers counted on is off: send them again (rule 11).
                rerun = _j.running && !_j.fallen && BrandDueBy(b.expireAt, _j.startedAt + Tune::kJudgmentFallMs);
                LogIr("brand-dispelled", Acore::StringFormat("target={} after={}ms reassign-runes={}", p->GetName(),
                    Tune::kBrandMs - (b.expireAt - _now), rerun ? 1 : 0));
            }
            it = _brands.erase(it);
            if (rerun)
                RegisterRuneStacks();
        }
    }

    // A Brand ran out (or is due at the fall): the player's color flips until the next reshuffle (s7 #26 (f) A).
    void ExpireBrand(Player* p, char const* how)
    {
        ++_brandFlips;
        if (_colors)
            _colors->Flip(p);
        LogIr("brand-expired", Acore::StringFormat("target={} how={} flips to {}", p->GetName(), how,
            MakersLights::ColorName(_colors ? _colors->ColorOf(p) : Color::None)));
    }

    // The ticks still owed by a Brand the script ends a moment early (its last one lands at its end).
    void FinishBrandTicks(Player* p, Brand& b)
    {
        for (; b.nextTickAt <= b.expireAt; b.nextTickAt += Tune::kBrandTickMs)
            Hit(me, p, SPELL_MAKERS_BRAND_TICK, Tune::kBrandTickPct(_heroic));
    }

    // ---- IR5 Wrath of Light (heroic) --------------------------------------------------------------------------------

    bool StartWrath(Player* forced)
    {
        Player* target = forced ? forced : RandomPlayer(FightPlayers(true));
        if (!target)
        {
            _wrathAt = _now + Tune::kBarRetryMs;
            return false;
        }
        SpellCastResult const result = me->CastSpell(target, SPELL_WRATH_OF_LIGHT, false);
        if (result != SPELL_CAST_OK)
        {
            _wrathAt = _now + Tune::kBarRetryMs;    // rule 15
            LogIr("wrath-refused", Acore::StringFormat("result={}", uint32(result)));
            return false;
        }
        _wrathAt = NextDue(_wrathAt, Tune::kWrathEveryMs, _now);
        _wrathCasting = true;
        _wrathEndsAt = _now + Tune::kWrathCastMs;
        _wrathTarget = target->GetGUID();
        _wrathTargetName = target->GetName();
        MechanicRef spread = Mechanic::Spread(me, Tune::kWrathHopYd, Ms(Tune::kWrathCastMs));
        if (spread.IsValid())
        {
            spread.Within(_bounds).ZTolerance(kSameFloorYd).Tag(TAG_WRATH_OF_LIGHT);
            _wrathSpread = spread.Handle();
        }
        ++_wraths;
        LogIr("wrath", Acore::StringFormat("target={}", _wrathTargetName));
        return true;
    }

    // Rule 15: a bar that ended with neither callback resolves by the clock.
    void CheckWrathBar()
    {
        if (_wrathCasting && _now >= _wrathEndsAt + Tune::kBarRetryMs)
            ResolveWrath("clock");
    }

    void ResolveWrath(char const* by)
    {
        Player* first = ObjectAccessor::GetPlayer(*me, _wrathTarget);
        std::vector<Player*> const players = FightPlayers(false);
        std::size_t firstIndex = players.size();
        std::vector<ChainPlayer> chain;
        for (std::size_t i = 0; i < players.size(); ++i)
        {
            if (players[i] == first)
                firstIndex = i;
            chain.push_back({ DungeonKit::PlaneOf(players[i]), players[i]->GetPositionZ(),
                _colors ? _colors->ColorOf(players[i]) : Color::None });
        }
        std::vector<std::size_t> const struck = WrathChain(chain, firstIndex);
        Color const bolt = firstIndex < chain.size() ? chain[firstIndex].color : Color::None;
        std::string detail;
        for (std::size_t n = 0; n < struck.size(); ++n)
        {
            Player* p = players[struck[n]];
            float const pct = n == 0 ? Tune::kWrathPct : WrathPct(bolt, chain[struck[n]].color);
            Hit(me, p, SPELL_WRATH_OF_LIGHT_HIT, pct);
            BossMechanics::Weakened::AddStack(p);
            detail += Acore::StringFormat(" {}:{:.0f}", p->GetName(), pct);
        }
        LogIr("wrath-chain", Acore::StringFormat("by={} color={} struck={}{}", by, MakersLights::ColorName(bolt),
            struck.size(), detail));
        EndWrath();
    }

    void EndWrath()
    {
        if (_wrathSpread)
            Mechanic::Cancel(me, _wrathSpread);
        _wrathSpread = {};
        _wrathCasting = false;
        _wrathTarget.Clear();
        _wrathTargetName.clear();
    }

    // ---- cleanup (RB-1: reset, evade, death and every pull undo everything, in one place) ---------------------------

    void Cleanup(char const* why)
    {
        bool const was = _engaged || _j.running;
        if (_j.running || !_j.conduit.IsEmpty() || !_j.stacks.empty())
            DropJudgment();
        else
            _j = JudgmentState();
        EndWrath();
        for (auto const& [guid, brand] : _brands)
            if (Player* p = ObjectAccessor::GetPlayer(*me, guid))
                p->RemoveAurasDueToSpell(SPELL_MAKERS_BRAND, me->GetGUID());
        _brands.clear();
        if (_hammer)
        {
            _hammer->Clear();
            _hammer.reset();
        }
        if (_colors)
        {
            _colors->Clear();
            _colors.reset();
        }
        me->RemoveAurasDueToSpell(SPELL_SHIELD);
        me->RemoveAurasDueToSpell(SPELL_EXPOSED);
        _arena.Reset();
        _engaged = false;
        _assigned = false;
        _now = 0;
        _hammerIndex = 0;
        _hadHammer = false;
        _lastHammerAt = 0;
        _judgments = 0;
        _shieldsBroken = 0;
        _judgmentsFinished = 0;
        _brandsCast = 0;
        _brandFlips = 0;
        _wraths = 0;
        _conduitsKilled = 0;
        if (was)
            LogIr("cleanup", why);
    }

    DungeonKit::ArenaGuard _arena;
    Arena _room;
    BossMechanics::SpotBounds _bounds;
    std::unique_ptr<MakersLights::InfusionFrame> _colors;
    std::unique_ptr<MakersLights::MakersHammer> _hammer;
    JudgmentState _j;
    std::unordered_map<ObjectGuid, Brand> _brands;
    ObjectGuid _wrathTarget;
    std::string _wrathTargetName;
    MechanicHandle _wrathSpread;
    Color _firstColor = Color::Holy;
    uint32 _now = 0;
    uint32 _assignAt = 0;
    uint32 _smashAt = 0;
    uint32 _hammerAt = 0;
    uint32 _judgmentAt = 0;
    uint32 _brandAt = 0;
    uint32 _wrathAt = 0;
    uint32 _wrathEndsAt = 0;
    uint32 _lastHammerAt = 0;
    uint32 _hammerIndex = 0;
    uint32 _judgments = 0;
    uint32 _shieldsBroken = 0;
    uint32 _judgmentsFinished = 0;
    uint32 _brandsCast = 0;
    uint32 _brandFlips = 0;
    uint32 _wraths = 0;
    uint32 _conduitsKilled = 0;
    bool _heroic = false;
    bool _engaged = false;
    bool _assigned = false;
    bool _hadHammer = false;
    bool _wrathCasting = false;
};

// The Keeper's Conduit 301220 (IR6, heroic): summoned by Ironaya with each Judgment shield, 12 yd from her. Still,
// passive, harmless; 16,000 health (UldamanRework.h Health::kKeepersConduit, set at the summon). It sums the damage
// humans (and their pets) deal it and the longest unbroken run a human kept it targeted (polled), and at its death
// tells her whether that was a human call (HumanCallCounts: 10% of its health, 3 s targeted, or the skull). Her
// Judgment's end despawns it (it sinks).
struct npc_uldaman_keepers_conduit : public ScriptedAI
{
    explicit npc_uldaman_keepers_conduit(Creature* creature) : ScriptedAI(creature) { }

    void Reset() override
    {
        me->SetReactState(REACT_PASSIVE);
        me->SetCombatMovement(false);
        me->SetControlled(true, UNIT_STATE_ROOT);
    }

    void IsSummonedBy(WorldObject* summoner) override
    {
        _summoner = summoner ? summoner->GetGUID() : ObjectGuid::Empty;
        me->SetDisplayId(DISPLAY_CONDUIT, Tune::kConduitScale);     // one call (rule 4)
        me->SetMaxHealth(Health::kKeepersConduit);
        me->SetHealth(Health::kKeepersConduit);
        me->CastSpell(me, SPELL_CONDUIT_RISE, true);
    }

    void AttackStart(Unit* /*who*/) override { }
    void MoveInLineOfSight(Unit* /*who*/) override { }
    void EnterEvadeMode(EvadeReason /*why*/) override { }    // it never resets: the Judgment's end takes it

    void DamageTaken(Unit* attacker, uint32& damage, DamageEffectType /*type*/, SpellSchoolMask /*mask*/) override
    {
        if (!attacker || !damage)
            return;
        Player* player = attacker->GetCharmerOrOwnerPlayerOrPlayerItself();
        if (player && !IsBotPlayer(player))
            _humanDamage += std::min<uint32>(damage, me->GetHealth());
    }

    void UpdateAI(uint32 diff) override
    {
        UldamanRework::NoAssist(me);
        _pollMs += diff;
        if (_pollMs < Tune::kHumanCallPollMs)
            return;
        uint32 const step = _pollMs;
        _pollMs = 0;
        if (HumanMarksOn(me).targeted)
        {
            _targetRunMs += step;
            _bestTargetRunMs = std::max(_bestTargetRunMs, _targetRunMs);
        }
        else
            _targetRunMs = 0;   // a tab-target and away starts over
    }

    void JustDied(Unit* /*killer*/) override
    {
        bool const human = HumanCallCounts(_humanDamage, me->GetMaxHealth(), _bestTargetRunMs, HumanMarksOn(me).skull);
        LogIr("conduit-call", Acore::StringFormat("human-damage={} of {} target-run={}ms human={}", _humanDamage,
            me->GetMaxHealth(), _bestTargetRunMs, human ? 1 : 0));
        if (Creature* ironaya = _summoner.IsEmpty() ? nullptr : me->GetMap()->GetCreature(_summoner))
            if (ironaya->IsAlive() && ironaya->IsAIEnabled)
                ironaya->AI()->SetData(kDataConduitDied, human ? 1 : 0);
    }

private:
    ObjectGuid _summoner;
    uint32 _pollMs = 0;
    uint32 _targetRunMs = 0;
    uint32 _bestTargetRunMs = 0;
    uint32 _humanDamage = 0;
};

namespace
{
    boss_ironaya_rework* IronayaAI(ChatHandler* handler)
    {
        Creature* boss = UldamanTest::FindBoss(handler, NPC_IRONAYA);
        if (!boss)
            return nullptr;
        auto* ai = boss->IsAIEnabled ? dynamic_cast<boss_ironaya_rework*>(boss->AI()) : nullptr;
        if (!ai)
            handler->SendErrorMessage("Ironaya does not run boss_ironaya_rework.");
        return ai;
    }

    bool Fire(ChatHandler* handler, int32 action, char const* what)
    {
        boss_ironaya_rework* ai = IronayaAI(handler);
        if (!ai)
            return false;
        if (!ai->GetData(DATA_TEST_ENGAGED))
        {
            handler->SendErrorMessage("Ironaya is not in combat: pull her first.");
            return false;
        }
        ai->DoAction(action);
        handler->PSendSysMessage("ironaya {}: due now. {}", what, ai->DescribeState());
        return true;
    }

    bool HandleInfo(ChatHandler* handler)
    {
        return UldamanTest::ShowBossInfo(handler, NPC_IRONAYA, BOSS_IRONAYA);
    }

    bool HandleState(ChatHandler* handler)
    {
        boss_ironaya_rework* ai = IronayaAI(handler);
        if (!ai)
            return false;
        handler->PSendSysMessage("ironaya: {}", ai->DescribeState());
        return true;
    }

    bool HandleHammer(ChatHandler* handler) { return Fire(handler, ACTION_TEST_HAMMER, "hammer"); }
    bool HandleJudgment(ChatHandler* handler) { return Fire(handler, ACTION_TEST_JUDGMENT, "judgment"); }
    bool HandleBrand(ChatHandler* handler) { return Fire(handler, ACTION_TEST_BRAND, "brand"); }
    bool HandleWrath(ChatHandler* handler) { return Fire(handler, ACTION_TEST_WRATH, "wrath"); }
    bool HandleSmash(ChatHandler* handler) { return Fire(handler, ACTION_TEST_SMASH, "smash"); }
    bool HandleReshuffle(ChatHandler* handler) { return Fire(handler, ACTION_TEST_RESHUFFLE, "reshuffle"); }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info",      HandleInfo,      SEC_GAMEMASTER, Console::No },
            { "state",     HandleState,     SEC_GAMEMASTER, Console::No },
            { "hammer",    HandleHammer,    SEC_GAMEMASTER, Console::No },
            { "judgment",  HandleJudgment,  SEC_GAMEMASTER, Console::No },
            { "brand",     HandleBrand,     SEC_GAMEMASTER, Console::No },
            { "wrath",     HandleWrath,     SEC_GAMEMASTER, Console::No },
            { "smash",     HandleSmash,     SEC_GAMEMASTER, Console::No },
            { "reshuffle", HandleReshuffle, SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_ironaya_rework()
{
    RegisterDungeonReworkCreatureAI(boss_ironaya_rework, UldamanRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_uldaman_keepers_conduit, UldamanRework::kInstanceScriptName);
    UldamanTest::RegisterBoss("ironaya", TestCommands());
}
