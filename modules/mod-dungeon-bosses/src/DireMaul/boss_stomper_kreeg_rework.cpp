/*
 * mod-dungeon-bosses, Dire Maul D11: Stomper Kreeg (14322), "The Drunkard" (hub rulings 69-74, 104, 108, 128, 130).
 * Build spec docs/dungeons/dire-maul-3-north.md "Stomper Kreeg" (SK1-SK7, Build spec 429-476) and the favor frame
 * (north doc 45-84); handoff section 3.5 D11 digest, 3.6, 3.8, 3.9 row 11, section 7 #16, #18, #33 (b), section 10.
 * Bound by apps/dbc-tools source/npcs/dire_maul/stomper_kreeg.py (SmartAI off on 14322); this WP's rev
 * (rev_stomper_kreeg_dire_maul.sql) drops his SmartAI rows and their action lists, adds his texts and the five mugs.
 * Pure rules and numbers: KreegLogic.h. His Da Court move: kreeg_court_move.cpp (registered from AddSC below).
 *
 *   SK1 Another Round at 8 s, then every 12 s (heroic 15 s); none after the tally: "ANOTHER ROUND!", a stomp that
 *       throws everyone within 8 yd back 10 yd for 15% (heroic 25%), the tank included (the throw shortened at the
 *       floor's edge, rule 44). After a Rum he drank: 16 yd and 50%.
 *   SK2 The mug(s) land with the stomp, 12 to 18 yd out on the hall floor (s7 #33 (b)), for 5 s: one on normal; heroic
 *       round n has n mugs (no design cap; technical ceiling 12, logged). The first player within 2.5 yd drinks it:
 *       Drunk (10% less damage and healing a stack, 40 s, refreshed). Unclaimed: he drinks it: Sloshed (15% more
 *       damage a stack, 1 yd of Whirlwind, the fight long). Each mug: a yell and the tally emote.
 *   SK3 The Hard Stuff (heroic, from round 2): each mug one of five drinks (its color under it, its name on it); per
 *       the drink table (Stout two stacks; Rum a 4 s fuse and an 8 yd burst on the others / his next stomp; Firewater
 *       a 6 yd puddle 20 s at 20% a second, carried 2 s by the drinker before it drops / his next Spit lit; Evermurky
 *       50% less healing taken 15 s / he heals 5%).
 *   SK4 Booze Spit at 14 s, then every 18 s: a 2 s bar, a 15 yd 60 degree cone at a random player: 50% (heroic 70%,
 *       lit 90% and the cone burns 10 s) and a stack of Drunk to everyone in it (not in the tally).
 *   SK5 Whirlwind at 20 s, then every 20 s: a 3 s bar, 8 yd + 1 yd a Sloshed around him: 60% (heroic 80%).
 *   SK6 Stagger: a player at 3+ Drunk lurches 5 yd every 8 s (kept on the floor).
 *   SK7 The tally at 10% health (hub ruling 73): the group ahead, he yields (KT-DM Yield: credit, chest and favor are
 *       the instance's); a tie or worse, he roars and fights to his death. He cannot die before the tally is decided.
 *
 * Every percent of his is multiplied by DamageMult(Sloshed) (his scripted hits ignore his modifiers, rule 2). Every
 * firing logs one INFO line "dire-maul-build kreeg <mechanic> ... hp=<pct> t=<s>"; `.dbtest diremaul kreeg
 * info|state|round|spit|whirlwind|stagger|contest|grog|stout|rum|firewater|evermurky` fires one on demand.
 *
 * Mirrored stock code (AGENTS.md credit rule): none (the stock fight was SmartAI rows).
 */

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "DireMaulKit.h"
#include "DireMaulRework.h"
#include "DireMaulTestCommand.h"
#include "DungeonKit.h"
#include "GameObject.h"
#include "InstanceScript.h"
#include "KreegLogic.h"
#include "Map.h"
#include "MechanicDescriptor.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "Random.h"
#include "ScriptedCreature.h"
#include "ScriptedGossip.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include <algorithm>
#include <cmath>
#include <string>
#include <unordered_map>
#include <vector>

using namespace Acore::ChatCommands;
using namespace DireMaulRework;
using namespace DireMaulKreeg;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;
using DungeonKit::IsHeroicMap;

void RegisterKreegCourtMove();      // kreeg_court_move.cpp: MOVE_KREEG_ROUND for Da Court

namespace
{
    char constexpr kKey[] = "kreeg";
    uint8 constexpr kSchoolPhysical = 0;    // SPELL_SCHOOL_NORMAL
    uint8 constexpr kSchoolNature = 3;      // SPELL_SCHOOL_NATURE
    uint8 constexpr kSchoolFire = 2;        // SPELL_SCHOOL_FIRE
    uint32 constexpr kPuddleLookMs = Tune::kFirewaterMs + 500;
    uint32 constexpr kGossipMenu = 5721;            // creature_template.gossip_menu_id (stock)
    uint32 constexpr kGossipKingOption = 0;         // "What do you mean, buy?! I'm the king now..."

    int32 MugAction(Drink d)
    {
        return int32(ACTION_TEST_MUG_FIRST) + int32(d);
    }

    Milliseconds Ms(uint64 ms)
    {
        return Milliseconds(ms);
    }

    bool CountsAsPlayer(Player const* player)
    {
        return player && player->IsInWorld() && player->IsAlive() && !player->IsGameMaster();
    }

    std::size_t RandomIndex(std::size_t n)
    {
        return n > 1 ? std::size_t(urand(0, uint32(n - 1))) : 0;
    }

    // The floor under (x, y) inside the hall's band (rule 51), else the hall's floor.
    float FloorZ(WorldObject const* o, Vec2 p)
    {
        if (!o || !o->GetMap())
            return kFloorFallbackZ;
        float const z = o->GetMap()->GetHeight(o->GetPhaseMask(), p.x, p.y, kFloorZMax, true, kFloorZMax - kFloorZMin);
        return InFloorBand(z) ? z : kFloorFallbackZ;
    }

    std::vector<Position> FloorOutline()
    {
        std::vector<Position> out;
        for (Vec2 const& p : kFloorPolygon)
            out.emplace_back(p.x, p.y, kFloorFallbackZ, 0.f);
        return out;
    }
}

struct boss_stomper_kreeg_rework : public BossAI
{
    explicit boss_stomper_kreeg_rework(Creature* creature)
        : BossAI(creature, BOSS_KREEG), _arena(ArenaFor(BOSS_KREEG), LeashOptions(kKey)),
        _room(ArenaFor(BOSS_KREEG)), _bounds(BoundsOf(KreegFloorArena()))
    {
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Encounter
    // ----------------------------------------------------------------------------------------------------------------

    void Reset() override
    {
        Cleanup("reset");
        _Reset();
        if (me->IsAlive() && !IsYielded(me))
            me->SetFullHealth();    // rule 47 (RB-71)
    }

    void JustEngagedWith(Unit* who) override
    {
        if (IsYielded(me))
            return;
        BossAI::JustEngagedWith(who);
        if (!me->IsEngaged())
            return;     // BossAI evaded

        Cleanup("pull");    // a `.dbtest` firing out of combat may have left something behind
        _heroic = IsHeroicMap(me);
        _engaged = true;
        _roundAt = Tune::kRoundFirstMs;
        _spitAt = Tune::kSpitFirstMs;
        _whirlAt = Tune::kWhirlFirstMs;
        me->SetEmoteState(EMOTE_ONESHOT_NONE);
        OnBossPull(me, kKey);
        BossMechanics::EncounterOptions options;
        options.bossStateId = BOSS_KREEG;
        Mechanic::BeginEncounter(me, options);
        _arena.Engage(me);
        Talk(SAY_AGGRO);
        Log("engage", Acore::StringFormat("heroic={} who={}", _heroic ? 1 : 0, who ? who->GetName() : "-"));
    }

    void EnterEvadeMode(EvadeReason why) override
    {
        if (IsYielded(me))
            return;     // he stands down at his throne spot (KT-DM's walk; YieldedTick finishes it)
        Log("evade", Acore::StringFormat("reason={} rounds={} tally={}-{}", uint32(why), _rounds, _tally.kreeg,
            _tally.players));
        Cleanup("evade");
        BossAI::EnterEvadeMode(why);
        if (me->IsAlive())
            me->SetFullHealth();    // rule 47 (RB-71)
    }

    void JustDied(Unit* killer) override
    {
        Talk(SAY_DEATH);
        Log("death", Acore::StringFormat("killer={} rounds={} tally={}-{} contest={} sloshed={}",
            killer ? killer->GetName() : "-", _rounds, _tally.kreeg, _tally.players, _contestDone ? 1 : 0,
            Sloshed()));
        BossAI::JustDied(killer);
        Cleanup("death");
    }

    // His stock SmartAI row 7 (dropped with the rest): the King's line in his menu 5721 closes the window. His vendor
    // option (type 3) stays the engine's.
    void sGossipSelect(Player* player, uint32 menuId, uint32 gossipListId) override
    {
        if (player && menuId == kGossipMenu && gossipListId == kGossipKingOption)
            CloseGossipMenuFor(player);
    }

    // SK7: he cannot die before the tally is decided; the hit that would take him to or past 10% (or kill him) leaves
    // him standing and the tally is decided on the next tick (never inside the damage hook: KT-DM's Yield contract).
    void DamageTaken(Unit* /*attacker*/, uint32& damage, DamageEffectType /*type*/, SpellSchoolMask /*mask*/) override
    {
        if (!_engaged || _contestDone)
            return;
        if (damage >= me->GetHealth())
            damage = me->GetHealth() > 1 ? uint32(me->GetHealth() - 1) : 0;
        if (float(me->GetHealth() - damage) * 100.f <= Tune::kContestPct * float(me->GetMaxHealth()))
            _contestDue = true;
    }

    // Rule 15: a bar that ended without its cast leaves nothing behind.
    void OnSpellFailed(SpellInfo const* spell) override
    {
        if (!spell)
            return;
        if (spell->Id == SPELL_BOOZE_SPIT)
        {
            CancelHandle(_spitZone);
            CancelHandle(_spitBurn);
            Log("spit-stopped", "the bar ended without the cast");
        }
        else if (spell->Id == SPELL_WHIRLWIND)
        {
            CancelHandle(_whirlZone);
            Log("whirlwind-stopped", "the bar ended without the cast");
        }
    }

    void DoAction(int32 action) override
    {
        if (!_engaged)
            return;
        if (action >= ACTION_TEST_MUG_FIRST && action < ACTION_TEST_MUG_FIRST + int32(kDrinkCount))
        {
            Vec2 const anchor = MugAnchor(DungeonKit::PlaneOf(me));
            MugPlan const plan = PlaceMugs(anchor, 1, RandomIndex);
            for (Vec2 const& at : plan.spots)
                SpawnMug(Drink(action - ACTION_TEST_MUG_FIRST), at);
            return;
        }
        switch (action)
        {
            case ACTION_TEST_ROUND:
                if (!_contestDone)
                    _roundAt = _now;
                break;
            case ACTION_TEST_SPIT:
                _spitAt = _now;
                break;
            case ACTION_TEST_WHIRLWIND:
                _whirlAt = _now;
                break;
            case ACTION_TEST_STAGGER:
                for (auto& [guid, due] : _staggerDue)
                    due = _now;
                UpdateStagger(true);
                break;
            case ACTION_TEST_CONTEST:
                if (!_contestDone)
                    _contestDue = true;
                break;
            default:
                break;
        }
    }

    uint32 GetData(uint32 id) const override
    {
        return id == DATA_TEST_ENGAGED ? (_engaged ? 1 : 0) : 0;
    }

    // `.dbtest diremaul kreeg state`.
    std::string DescribeState() const
    {
        return Acore::StringFormat("engaged={} heroic={} t={}s hp={:.1f} | round {} in {} | spit in {}{} | whirlwind "
            "in {} ({:.0f} yd) | mugs up={} | tally kreeg={} strangers={} contest={} | sloshed={} rum-stomp={} "
            "staggering={} pending={}", _engaged ? 1 : 0, _heroic ? 1 : 0, _now / 1000, me->GetHealthPct(),
            _rounds + 1, Until(_roundAt), Until(_spitAt), _litSpit ? " (lit)" : "", Until(_whirlAt),
            WhirlRadius(Sloshed()), _mugs.size(), _tally.kreeg, _tally.players,
            _contestDone ? "decided" : (_contestDue ? "due" : "open"), Sloshed(), _rumStomp ? 1 : 0,
            _staggerDue.size(), _pending.size());
    }

    void UpdateAI(uint32 diff) override
    {
        DireMaulRework::NoAssist(me);   // rule 29, LESSONS L1: every tick, before UpdateVictim
        if (IsYielded(me))
        {
            YieldedTick(me);    // KT-DM: a walk that ended short is finished by a teleport
            return;
        }
        if (!me->IsInCombat())
            UpdateIdle(diff);
        if (!UpdateVictim())
            return;
        if (!_arena.Update(me, diff))
            return;     // off his hall, or nobody in it for 10 s: evading
        if (!_engaged)
            return;

        _now += diff;
        if (!_contestDone && (_contestDue || ContestDue(me->GetHealthPct())))
        {
            if (DecideTheTally())
                return;     // he yielded
        }
        UpdateMugs(diff);
        UpdatePending();
        UpdateStagger(false);
        if (!_contestDone && _now >= _roundAt)
            StartRound();
        if (me->HasUnitState(UNIT_STATE_CASTING))
            return;
        if (_now >= _whirlAt && StartWhirlwind())
            return;
        if (_now >= _spitAt && StartSpit())
            return;
        DoMeleeAttackIfReady();
    }

private:
    struct Mug
    {
        Drink drink = DRINK_GROG;
        Vec2 at;
        float z = kFloorFallbackZ;
        ObjectGuid go;
        ObjectGuid disc;
        MechanicHandle soak;
        uint32 expiresAt = 0;
    };

    enum class PendingKind : uint8
    {
        FirewaterDrop,  // the carried ring drops: the puddle where the drinker stands
        RumBurst,       // the fuse ends: the burst look on the drinker
    };

    struct Pending
    {
        PendingKind kind = PendingKind::FirewaterDrop;
        uint64 at = 0;
        ObjectGuid player;
        Vec2 fallback;          // the mug's spot (a drinker gone or off the floor)
        MechanicHandle carry;
    };

    // ---- the players ------------------------------------------------------------------------------------------------

    // The players of the fight: alive, not GMs, in combat with him, in his hall (rule 5).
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

    uint32 Sloshed() const
    {
        return me->GetAuraCount(SPELL_SLOSHED);
    }

    float Mult() const
    {
        return DamageMult(Sloshed());
    }

    // `n` more stacks of `spell` from him on `target` (a fresh aura is one stack; the duration refreshes).
    void AddStacks(Unit* target, uint32 spell, uint32 n)
    {
        if (!target || !n)
            return;
        Aura* aura = target->GetAura(spell, me->GetGUID());
        if (!aura)
        {
            aura = me->AddAura(spell, target);
            if (!aura)
                return;
            --n;
        }
        uint32 const have = std::min<uint32>(aura->GetStackAmount(), Tune::kStackCeiling);
        uint32 const add = std::min<uint32>(n, Tune::kStackCeiling - have);
        if (add)
            aura->ModStackAmount(int32(add));
    }

    // A player gains `n` Drunk (the aura, and the stock drunken screen the Spit used to give).
    void MakeDrunk(Player* player, uint32 n)
    {
        AddStacks(player, SPELL_DRUNK, n);
        player->SetDrunkValue(uint8(std::min<uint32>(100, player->GetDrunkValue() + Tune::kDrunkScreenPerStack * n)));
        _drinkers.insert(player->GetGUID());
    }

    // ---- SK1 Another Round ------------------------------------------------------------------------------------------

    void StartRound()
    {
        uint32 const index = _rounds++;
        _roundAt = NextDue(_roundAt, Tune::RoundEveryMs(_heroic), _now);
        Talk(SAY_ANOTHER_ROUND);
        Stomp();
        uint32 const count = RoundMugCount(_heroic, index);
        if (MugCeilingReached(_heroic, index))
            Log("mug-ceiling", Acore::StringFormat("round={} mugs={} (rule 48: technical, not a design cap)",
                index + 1, count));
        bool const typed = RoundIsTyped(_heroic, index);
        Vec2 const anchor = MugAnchor(DungeonKit::PlaneOf(me));
        MugPlan const plan = PlaceMugs(anchor, count, RandomIndex);
        std::string drinks;
        for (Vec2 const& at : plan.spots)
        {
            Drink const drink = PickDrink(typed, RandomIndex);
            SpawnMug(drink, at);
            drinks += Acore::StringFormat(" {}", kDrinkKeys[drink]);
        }
        Log("round", Acore::StringFormat("round={} mugs={} placed={} widened={} short={} anchor=({:.1f}, {:.1f}) "
            "next_in={}:{}", index + 1, count, plan.spots.size(), plan.widened ? 1 : 0, plan.shortBy, anchor.x,
            anchor.y, _roundAt - _now, drinks));
        if (plan.widened)
            Log("mugs-widened", Acore::StringFormat("round={} (s7 #33 (b): the 10 to 22 yd ring)", index + 1));
    }

    void Stomp()
    {
        bool const rum = _rumStomp;
        _rumStomp = false;
        float const radius = rum ? Tune::kRumStompRadiusYd : Tune::kStompRadiusYd;
        float const pct = (rum ? Tune::kRumStompPct : Tune::StompPct(_heroic)) * Mult();
        me->CastSpell(me, SPELL_STOMP_LOOK, true);
        Vec2 const center = DungeonKit::PlaneOf(me);
        float const speedXY = DungeonKit::PushSpeedXY(Tune::kStompThrowYd, Tune::kStompSpeedZ);
        uint32 hit = 0;
        uint32 shortened = 0;
        for (Player* player : FightPlayers())
        {
            if (me->GetExactDist2d(player) > radius || std::fabs(player->GetPositionZ() - me->GetPositionZ()) > 5.f)
                continue;
            ++hit;
            int32 const amount = int32(DungeonKit::RefFlatOn(me, player, pct));
            me->CastCustomSpell(player, SPELL_STOMP_HIT, &amount, nullptr, nullptr, true);
            if (!player->IsAlive())
                continue;
            Vec2 const at = DungeonKit::PlaneOf(player);
            float bearing = DungeonKit::Distance(center, at) < 0.5f ? frand(0.f, DungeonKit::kTwoPi)
                : DungeonKit::BearingTo(center, at);
            float const yd = ThrowOnFloor(at, bearing, Tune::kStompThrowYd);
            if (yd < Tune::kStompThrowYd - 0.01f)
                ++shortened;
            if (yd <= 0.5f)
                continue;
            Vec2 const from = DungeonKit::Advance(at, bearing, -1.f);
            player->KnockbackFrom(from.x, from.y, yd >= Tune::kStompThrowYd - 0.01f ? speedXY
                : DungeonKit::PushSpeedXY(yd, Tune::kStompSpeedZ), Tune::kStompSpeedZ);
        }
        Log("stomp", Acore::StringFormat("round={} radius={:.0f} pct={:.1f} rum={} hit={} shortened={}", _rounds,
            radius, pct, rum ? 1 : 0, hit, shortened));
    }

    // ---- SK2 / SK3 the mugs -----------------------------------------------------------------------------------------

    void SpawnMug(Drink drink, Vec2 at)
    {
        Mug mug;
        mug.drink = drink;
        mug.at = at;
        mug.z = FloorZ(me, at);
        mug.expiresAt = _now + Tune::kMugLifeMs;
        if (GameObject* go = me->SummonGameObject(MugEntry(drink), at.x, at.y, mug.z, frand(0.f, DungeonKit::kTwoPi),
            0.f, 0.f, 0.f, 0.f, Tune::kMugLifeMs / 1000 + 2))
            mug.go = go->GetGUID();
        if (TempSummon* disc = me->SummonCreature(NPC_MUG_DISC, Position(at.x, at.y, mug.z, 0.f),
            TEMPSUMMON_TIMED_DESPAWN, Tune::kMugLifeMs + 1000))
        {
            disc->SetReactState(REACT_PASSIVE);
            disc->SetDisplayId(kDrinkDiscDisplays[drink], Tune::kMugDiscRadiusYd / kDiscQuadRadiusYd);
            mug.disc = disc->GetGUID();
        }
        BossMechanics::Ordering order;     // BM-D1 F58: fewest Drunk first; DPS, then the tank, the healer last
        order.auraSpell = SPELL_DRUNK;
        order.ascending = true;
        order.roleLater = BossMechanics::Role::Tank;
        order.roleLast = BossMechanics::Role::Healer;
        MechanicRef ref = Mechanic::Soak(me, BossMechanics::Anchor(Position(at.x, at.y, mug.z, 0.f)),
            Tune::kMugClaimYd, 1, Ms(Tune::kMugLifeMs));
        ref.Order(order).OneClaimPerBot().MissedSoak(BossMechanics::MissedSoakMode::Never).Within(_bounds)
            .Color(BossMechanics::Color::Blue).Tag(TAG_MUG);
        mug.soak = ref.Handle();
        _mugs.push_back(mug);
    }

    void RemoveMug(Mug& mug)
    {
        CancelHandle(mug.soak);
        if (GameObject* go = mug.go.IsEmpty() ? nullptr : me->GetMap()->GetGameObject(mug.go))
            go->DespawnOrUnsummon();
        if (Creature* disc = mug.disc.IsEmpty() ? nullptr : me->GetMap()->GetCreature(mug.disc))
            disc->DespawnOrUnsummon();
        mug.go.Clear();
        mug.disc.Clear();
    }

    // Every 250 ms: the nearest player on a mug drinks it; a mug nobody took in 5 s is his.
    void UpdateMugs(uint32 diff)
    {
        if (_mugs.empty())
            return;
        _mugPollMs += diff;
        if (_mugPollMs < Tune::kMugPollMs)
            return;
        _mugPollMs = 0;
        std::vector<Player*> const players = FightPlayers();
        for (auto it = _mugs.begin(); it != _mugs.end();)
        {
            Player* best = nullptr;
            float bestD = Tune::kMugClaimYd;
            for (Player* player : players)
            {
                if (std::fabs(player->GetPositionZ() - it->z) > Tune::kMugZBandYd)
                    continue;
                float const d = player->GetExactDist2d(it->at.x, it->at.y);
                if (d <= bestD)
                {
                    bestD = d;
                    best = player;
                }
            }
            if (best)
                PlayerDrinks(*it, best);
            else if (_now >= it->expiresAt)
                KreegDrinks(*it);
            else
            {
                ++it;
                continue;
            }
            RemoveMug(*it);
            it = _mugs.erase(it);
        }
    }

    void TallyEmote()
    {
        me->TextEmote(Acore::StringFormat("Kreeg {}, strangers {}.", _tally.kreeg, _tally.players), nullptr, false);
    }

    void PlayerDrinks(Mug const& mug, Player* player)
    {
        _tally.Count(true);
        MakeDrunk(player, StacksOf(mug.drink));
        Talk(SAY_HEY, player);
        TallyEmote();
        switch (mug.drink)
        {
            case DRINK_RUM:
            {
                me->CastSpell(player, SPELL_RUM_FUSE, true);
                float const pct = Tune::kRumPct * Mult();
                MechanicRef ref = Mechanic::RunOut(me, player, Tune::kRumRadiusYd, Ms(Tune::kRumFuseMs));
                ref.Damage(pct).TankDamage(pct).Spell(SPELL_RUM_BURST).Within(_bounds)
                    .Color(BossMechanics::Color::Red).Tag(TAG_RUM);
                Track(ref.Handle());
                _pending.push_back({ PendingKind::RumBurst, _now + Tune::kRumFuseMs, player->GetGUID(), mug.at, {} });
                break;
            }
            case DRINK_FIREWATER:
            {
                BossMechanics::DropSpotRule rule;
                rule.Room(FloorOutline());
                rule.away = true;
                rule.bounds = _bounds;
                MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(player), Tune::kFirewaterRadiusYd,
                    Ms(Tune::kFirewaterCarryMs));
                ref.DropSpot(rule).Within(_bounds).Color(BossMechanics::Color::Orange).Tag(TAG_FIREWATER_CARRY);
                MechanicHandle const carry = ref.Handle();
                Track(carry);
                _pending.push_back({ PendingKind::FirewaterDrop, _now + Tune::kFirewaterCarryMs, player->GetGUID(),
                    mug.at, carry });
                break;
            }
            case DRINK_EVERMURKY:
                me->CastSpell(player, SPELL_EVERMURKY, true);
                break;
            default:
                break;
        }
        Log("drink", Acore::StringFormat("who=player player={} drink={} drunk={} tally={}-{}", player->GetName(),
            kDrinkKeys[mug.drink], player->GetAuraCount(SPELL_DRUNK), _tally.kreeg, _tally.players));
    }

    void KreegDrinks(Mug const& mug)
    {
        _tally.Count(false);
        AddStacks(me, SPELL_SLOSHED, StacksOf(mug.drink));
        Talk(SAY_KREEGS);
        TallyEmote();
        switch (mug.drink)
        {
            case DRINK_RUM:
                _rumStomp = true;
                break;
            case DRINK_FIREWATER:
                _litSpit = true;
                break;
            case DRINK_EVERMURKY:
            {
                int32 const heal = int32(float(me->GetMaxHealth()) * Tune::kEvermurkyHealPct / 100.f);
                me->CastCustomSpell(me, SPELL_EVERMURKY_HEAL, &heal, nullptr, nullptr, true);
                break;
            }
            default:
                break;
        }
        uint32 const sloshed = Sloshed();
        if (WhirlCeilingReached(sloshed))
            Log("whirlwind-ceiling", Acore::StringFormat("sloshed={} radius={:.0f} (rule 48: technical)", sloshed,
                WhirlRadius(sloshed)));
        Log("drink", Acore::StringFormat("who=kreeg drink={} sloshed={} mult={:.2f} tally={}-{}",
            kDrinkKeys[mug.drink], sloshed, Mult(), _tally.kreeg, _tally.players));
    }

    // The Firewater drops and the Rum's burst look, on the fight clock.
    void UpdatePending()
    {
        for (auto it = _pending.begin(); it != _pending.end();)
        {
            if (_now < it->at)
            {
                ++it;
                continue;
            }
            Pending p = *it;
            it = _pending.erase(it);
            Player* player = ObjectAccessor::GetPlayer(*me, p.player);
            if (p.kind == PendingKind::RumBurst)
            {
                if (CountsAsPlayer(player))
                    player->CastSpell(player, SPELL_RUM_BURST_LOOK, true);
                continue;
            }
            CancelHandle(p.carry);
            Vec2 at = p.fallback;
            if (CountsAsPlayer(player) && InFloor(DungeonKit::PlaneOf(player)))
                at = DungeonKit::PlaneOf(player);
            DropPuddle(at, player ? player->GetName() : std::string("-"));
        }
    }

    void DropPuddle(Vec2 at, std::string const& who)
    {
        float const z = FloorZ(me, at);
        Position const pos(at.x, at.y, z, 0.f);
        if (TempSummon* look = me->SummonCreature(NPC_FIREWATER_PUDDLE, pos, TEMPSUMMON_TIMED_DESPAWN, kPuddleLookMs))
        {
            look->SetReactState(REACT_PASSIVE);
            look->CastSpell(look, SPELL_FIREWATER_LOOK, true);
        }
        float const pct = Tune::kFirewaterPct * Mult();
        MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(pos), Tune::kFirewaterRadiusYd, Ms(500));
        ref.Persistent(Ms(Tune::kFirewaterMs), Ms(Tune::kFirewaterTickMs)).Damage(pct).TankDamage(pct)
            .Spell(SPELL_FIREWATER_BURN).Within(_bounds).Color(BossMechanics::Color::Orange).Tag(TAG_FIREWATER);
        Track(ref.Handle());
        Log("firewater", Acore::StringFormat("drinker={} at=({:.1f}, {:.1f}) pct={:.1f}", who, at.x, at.y, pct));
    }

    // ---- SK4 Booze Spit ---------------------------------------------------------------------------------------------

    bool StartSpit()
    {
        std::vector<Player*> players = FightPlayers();
        if (players.empty())
        {
            _spitAt = _now + Tune::kRetryMs;
            return false;
        }
        std::vector<Player*> fresh;
        for (Player* player : players)
            if (!_lastSpitTargets.count(player->GetGUID()))
                fresh.push_back(player);
        std::vector<Player*> const& from = fresh.empty() ? players : fresh;     // rule 46
        Player* target = from[RandomIndex(from.size())];
        me->SetFacingToObject(target);
        SpellCastResult const result = me->CastSpell(me, SPELL_BOOZE_SPIT, false);
        if (result != SPELL_CAST_OK)
        {
            _spitAt = _now + Tune::kRetryMs;    // rule 15
            Log("spit-refused", Acore::StringFormat("result={}", uint32(result)));
            return false;
        }
        _spitAt = NextDue(_spitAt, Tune::kSpitEveryMs, _now);
        _lastSpitTargets.clear();
        _lastSpitTargets.insert(target->GetGUID());
        bool const lit = _litSpit;
        _litSpit = false;
        float const pct = (lit ? Tune::kLitSpitPct : Tune::SpitPct(_heroic)) * Mult();
        Position apex = me->GetPosition();
        apex.SetOrientation(me->GetAngle(target));
        Creature* self = me;
        boss_stomper_kreeg_rework* ai = this;
        MechanicRef ref = Mechanic::Zone(me, BossMechanics::Shapes::Cone(BossMechanics::Anchor(apex),
            Tune::kSpitAngleDeg, Tune::kSpitLengthYd), Ms(Tune::kSpitCastMs));
        ref.Damage(pct).TankDamage(pct).School(lit ? kSchoolFire : kSchoolNature)
            .Spell(lit ? SPELL_LIT_SPIT_HIT : SPELL_BOOZE_SPIT_HIT).Within(_bounds)
            .Color(lit ? BossMechanics::Color::Orange : BossMechanics::Color::Red).Tag(TAG_SPIT)
            .OnHit([self, ai](Unit* hit)
            {
                if (Player* p = hit ? hit->ToPlayer() : nullptr)
                    if (p->IsAlive() && self->IsAlive())
                        ai->MakeDrunk(p, 1);    // a spat stack: not a mug, not in the tally
            });
        _spitZone = ref.Handle();
        Track(_spitZone);
        if (lit)
        {
            me->CastSpell(me, SPELL_LIT_SPIT_LOOK, true);
            float const burn = Tune::kLitBurnPct * Mult();
            MechanicRef fire = Mechanic::Zone(me, BossMechanics::Shapes::Cone(BossMechanics::Anchor(apex),
                Tune::kSpitAngleDeg, Tune::kSpitLengthYd), Ms(Tune::kSpitCastMs + Tune::kLitBurnLeadMs));
            fire.Persistent(Ms(Tune::kLitBurnMs), Ms(Tune::kLitBurnTickMs)).Damage(burn).TankDamage(burn)
                .School(kSchoolFire).Spell(SPELL_LIT_SPIT_BURN).Within(_bounds).Color(BossMechanics::Color::Orange)
                .Tag(TAG_LIT_SPIT);
            _spitBurn = fire.Handle();
            Track(_spitBurn);
        }
        Log("spit", Acore::StringFormat("target={} pct={:.1f} lit={} next_in={}", target->GetName(), pct, lit ? 1 : 0,
            _spitAt - _now));
        return true;
    }

    // ---- SK5 Whirlwind ----------------------------------------------------------------------------------------------

    bool StartWhirlwind()
    {
        SpellCastResult const result = me->CastSpell(me, SPELL_WHIRLWIND, false);
        if (result != SPELL_CAST_OK)
        {
            _whirlAt = _now + Tune::kRetryMs;   // rule 15
            Log("whirlwind-refused", Acore::StringFormat("result={}", uint32(result)));
            return false;
        }
        _whirlAt = NextDue(_whirlAt, Tune::kWhirlEveryMs, _now);
        uint32 const sloshed = Sloshed();
        float const radius = WhirlRadius(sloshed);
        float const pct = Tune::WhirlPct(_heroic) * Mult();
        MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(me), radius, Ms(Tune::kWhirlCastMs));
        ref.Damage(pct).TankDamage(pct).School(kSchoolPhysical).Spell(SPELL_WHIRLWIND_HIT).Within(_bounds)
            .Color(BossMechanics::Color::Red).Tag(TAG_WHIRLWIND);
        _whirlZone = ref.Handle();
        Track(_whirlZone);
        Log("whirlwind", Acore::StringFormat("radius={:.0f} sloshed={} pct={:.1f} next_in={}", radius, sloshed, pct,
            _whirlAt - _now));
        return true;
    }

    // ---- SK6 Stagger ------------------------------------------------------------------------------------------------

    void UpdateStagger(bool now)
    {
        std::unordered_map<ObjectGuid, uint32> keep;
        for (Player* player : FightPlayers())
        {
            if (player->GetAuraCount(SPELL_DRUNK) < Tune::kStaggerStacks)
                continue;
            auto const it = _staggerDue.find(player->GetGUID());
            uint32 due = it == _staggerDue.end() ? _now + Tune::kStaggerEveryMs : it->second;
            if (now || _now >= due)
            {
                DoLurch(player);
                due = _now + Tune::kStaggerEveryMs;
            }
            keep[player->GetGUID()] = due;
        }
        _staggerDue.swap(keep);
    }

    void DoLurch(Player* player)
    {
        Vec2 const at = DungeonKit::PlaneOf(player);
        std::optional<DireMaulKreeg::Lurch> const lurch = StaggerLurch(at, RandomIndex);
        if (!lurch || lurch->distance <= 0.5f)
        {
            Log("stagger-held", Acore::StringFormat("player={} (no floor to lurch on)", player->GetName()));
            return;
        }
        Vec2 const from = DungeonKit::Advance(at, lurch->bearing, -1.f);
        player->KnockbackFrom(from.x, from.y, DungeonKit::PushSpeedXY(lurch->distance, Tune::kStaggerSpeedZ),
            Tune::kStaggerSpeedZ);
        player->CastSpell(player, SPELL_STAGGER_LOOK, true);
        Log("stagger", Acore::StringFormat("player={} drunk={} yd={:.1f}", player->GetName(),
            player->GetAuraCount(SPELL_DRUNK), lurch->distance));
    }

    // ---- SK7 the tally ----------------------------------------------------------------------------------------------

    // Returns true when he yielded (the AI stands down).
    bool DecideTheTally()
    {
        _contestDone = true;
        _contestDue = false;
        uint32 vanished = 0;
        for (Mug& mug : _mugs)
        {
            RemoveMug(mug);
            ++vanished;
        }
        _mugs.clear();
        ContestVerdict const verdict = DecideContest(_tally.players, _tally.kreeg);
        Log("contest", Acore::StringFormat("kreeg={} strangers={} verdict={} mugs-vanished={}", _tally.kreeg,
            _tally.players, verdict == ContestVerdict::Yield ? "yield" : "kreeg-wins", vanished));
        if (verdict == ContestVerdict::KreegWins)
        {
            Talk(SAY_KREEG_WINS);
            return false;
        }
        Talk(SAY_YIELD);
        YieldSpec spec;
        spec.why = "contest";
        spec.clearPlayerAuras = { SPELL_DRUNK, SPELL_EVERMURKY, SPELL_RUM_FUSE };
        spec.summons = &summons;
        YieldResult const result = Yield(me, BOSS_KREEG, spec);
        Log("yield", Acore::StringFormat("result={}", YieldResultName(result)));
        if (result != YieldResult::Yielded)
            return false;   // refused: the fight goes on to his death (no favor)
        StandDown();
        return true;
    }

    // After the yield: KT-DM ended his encounter, despawned his summons and walks him to his throne spot; the rest of
    // the fight's state goes here (no registry call: the encounter is over).
    void StandDown()
    {
        for (Mug& mug : _mugs)
            RemoveMug(mug);
        _mugs.clear();
        _live.clear();
        _spitZone = {};
        _spitBurn = {};
        _whirlZone = {};
        _pending.clear();
        _staggerDue.clear();
        ResetDrunkScreens();
        _engaged = false;
        _arena.Reset();
        events.Reset();
        scheduler.CancelAll();
        me->RemoveAurasDueToSpell(SPELL_SLOSHED);
    }

    // ---- idle (stock row 0: every 20 s out of combat, emote state 10, 12 or 64) -------------------------------------

    void UpdateIdle(uint32 diff)
    {
        if (!me->IsAlive() || _engaged)
            return;
        _idleMs += diff;
        if (_idleMs < Tune::kIdleEmoteEveryMs)
            return;
        _idleMs = 0;
        me->SetEmoteState(Emote(Tune::kIdleEmoteStates[RandomIndex(Tune::kIdleEmoteStates.size())]));
    }

    // ---- bookkeeping, cleanup ---------------------------------------------------------------------------------------

    void Track(MechanicHandle handle)
    {
        if (handle)
            _live.push_back(handle);
    }

    void CancelHandle(MechanicHandle& handle)
    {
        if (handle)
            Mechanic::Cancel(me, handle);
        handle = {};
    }

    std::string Until(uint64 at) const
    {
        return at > _now ? std::to_string(at - _now) : std::string("0");
    }

    void Log(char const* mechanic, std::string const& detail) const
    {
        DungeonKit::LogMechanic(kLogDungeon, kKey, mechanic, Acore::StringFormat("{}{}hp={:.1f} t={:.1f}", detail,
            detail.empty() ? "" : " ", me->GetHealthPct(), float(_now) / 1000.f));
    }

    void ResetDrunkScreens()
    {
        for (ObjectGuid const& guid : _drinkers)
            if (Player* player = ObjectAccessor::GetPlayer(*me, guid))
                player->SetDrunkValue(0);
        _drinkers.clear();
    }

    // RB-1: everything of the pull in one place: the registry handles, the mugs and their discs, the puddles (his
    // summons), his bars, his Sloshed, the players' Drunk, Evermurky and fuse and their drunken screens, the clocks,
    // counters and latches, the leash. Safe twice.
    void Cleanup(char const* why)
    {
        bool const was = _engaged;
        _engaged = false;
        for (MechanicHandle const& handle : _live)
            Mechanic::Cancel(me, handle);
        _live.clear();
        _spitZone = {};
        _spitBurn = {};
        _whirlZone = {};
        for (Mug& mug : _mugs)
            RemoveMug(mug);
        _mugs.clear();
        _pending.clear();
        _staggerDue.clear();
        _lastSpitTargets.clear();
        summons.DespawnAll();
        if (me->IsAlive())
            me->InterruptNonMeleeSpells(false);
        me->RemoveAurasDueToSpell(SPELL_SLOSHED);
        uint32 cleared = 0;
        if (Map* map = me->FindMap())
            for (auto const& ref : map->GetPlayers())
                if (Player* player = ref.GetSource())
                    if (player->HasAura(SPELL_DRUNK) || player->HasAura(SPELL_EVERMURKY)
                        || player->HasAura(SPELL_RUM_FUSE))
                    {
                        player->RemoveAurasDueToSpell(SPELL_DRUNK);
                        player->RemoveAurasDueToSpell(SPELL_EVERMURKY);
                        player->RemoveAurasDueToSpell(SPELL_RUM_FUSE);
                        ++cleared;
                    }
        ResetDrunkScreens();
        _tally = {};
        _now = 0;
        _roundAt = 0;
        _spitAt = 0;
        _whirlAt = 0;
        _mugPollMs = 0;
        _rounds = 0;
        _contestDue = false;
        _contestDone = false;
        _rumStomp = false;
        _litSpit = false;
        _arena.Reset();
        if (was || cleared)
            Log("cleanup", Acore::StringFormat("why={} players-cleared={}", why, cleared));
    }

    DungeonKit::ArenaGuard _arena;
    Arena _room;
    BossMechanics::SpotBounds _bounds;
    std::vector<MechanicHandle> _live;
    MechanicHandle _spitZone;
    MechanicHandle _spitBurn;
    MechanicHandle _whirlZone;
    std::vector<Mug> _mugs;
    std::vector<Pending> _pending;
    std::unordered_map<ObjectGuid, uint32> _staggerDue;
    GuidSet _lastSpitTargets;
    GuidSet _drinkers;
    Tally _tally;
    uint64 _now = 0;
    uint64 _roundAt = 0;
    uint64 _spitAt = 0;
    uint64 _whirlAt = 0;
    uint32 _mugPollMs = 0;
    uint32 _idleMs = 0;
    uint32 _rounds = 0;
    bool _heroic = false;
    bool _engaged = false;
    bool _contestDue = false;
    bool _contestDone = false;
    bool _rumStomp = false;
    bool _litSpit = false;
};

namespace
{
    boss_stomper_kreeg_rework* KreegAI(ChatHandler* handler)
    {
        Creature* boss = DireMaulTest::FindBoss(handler, NPC_KREEG);
        if (!boss)
            return nullptr;
        auto* ai = boss->IsAIEnabled ? dynamic_cast<boss_stomper_kreeg_rework*>(boss->AI()) : nullptr;
        if (!ai)
            handler->SendErrorMessage("{}", "Stomper Kreeg is not running boss_stomper_kreeg_rework (check the "
                "ScriptName).");
        return ai;
    }

    bool Fire(ChatHandler* handler, int32 action, char const* what)
    {
        boss_stomper_kreeg_rework* ai = KreegAI(handler);
        if (!ai)
            return false;
        if (!ai->GetData(DATA_TEST_ENGAGED))
        {
            handler->SendErrorMessage("{}", "Stomper Kreeg is not in combat: pull him first.");
            return false;
        }
        ai->DoAction(action);
        handler->PSendSysMessage("kreeg {}: fired. {}", what, ai->DescribeState());
        return true;
    }

    bool HandleInfo(ChatHandler* handler)
    {
        return DireMaulTest::ShowBossInfo(handler, NPC_KREEG, BOSS_KREEG);
    }

    bool HandleState(ChatHandler* handler)
    {
        boss_stomper_kreeg_rework* ai = KreegAI(handler);
        if (!ai)
            return false;
        handler->PSendSysMessage("kreeg: {}", ai->DescribeState());
        return true;
    }

    bool HandleRound(ChatHandler* handler) { return Fire(handler, ACTION_TEST_ROUND, "round"); }
    bool HandleSpit(ChatHandler* handler) { return Fire(handler, ACTION_TEST_SPIT, "spit"); }
    bool HandleWhirlwind(ChatHandler* handler) { return Fire(handler, ACTION_TEST_WHIRLWIND, "whirlwind"); }
    bool HandleStagger(ChatHandler* handler) { return Fire(handler, ACTION_TEST_STAGGER, "stagger"); }
    bool HandleContest(ChatHandler* handler) { return Fire(handler, ACTION_TEST_CONTEST, "contest"); }
    bool HandleGrog(ChatHandler* handler) { return Fire(handler, MugAction(DRINK_GROG), "grog"); }
    bool HandleStout(ChatHandler* handler) { return Fire(handler, MugAction(DRINK_STOUT), "stout"); }
    bool HandleRum(ChatHandler* handler) { return Fire(handler, MugAction(DRINK_RUM), "rum"); }
    bool HandleFirewater(ChatHandler* handler)
    {
        return Fire(handler, MugAction(DRINK_FIREWATER), "firewater");
    }
    bool HandleEvermurky(ChatHandler* handler)
    {
        return Fire(handler, MugAction(DRINK_EVERMURKY), "evermurky");
    }

    ChatCommandTable const& KreegTestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info",       HandleInfo,       SEC_GAMEMASTER, Console::No },
            { "state",      HandleState,      SEC_GAMEMASTER, Console::No },
            { "round",      HandleRound,      SEC_GAMEMASTER, Console::No },
            { "spit",       HandleSpit,       SEC_GAMEMASTER, Console::No },
            { "whirlwind",  HandleWhirlwind,  SEC_GAMEMASTER, Console::No },
            { "stagger",    HandleStagger,    SEC_GAMEMASTER, Console::No },
            { "contest",    HandleContest,    SEC_GAMEMASTER, Console::No },
            { "grog",       HandleGrog,       SEC_GAMEMASTER, Console::No },
            { "stout",      HandleStout,      SEC_GAMEMASTER, Console::No },
            { "rum",        HandleRum,        SEC_GAMEMASTER, Console::No },
            { "firewater",  HandleFirewater,  SEC_GAMEMASTER, Console::No },
            { "evermurky",  HandleEvermurky,  SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_stomper_kreeg_rework()
{
    RegisterDungeonReworkCreatureAI(boss_stomper_kreeg_rework, DireMaulRework::kInstanceScriptName);
    DireMaulTest::RegisterBoss("kreeg", KreegTestCommands());
    RegisterKreegCourtMove();
}
