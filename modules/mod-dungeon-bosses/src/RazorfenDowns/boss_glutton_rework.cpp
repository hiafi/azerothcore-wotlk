/*
 * mod-dungeon-bosses, Razorfen Downs D4: Glutton (8567), slot SLOT_GLUTTON (2), the abomination in the lowest hall
 * (guid 87242). Normal at 37 (124,000), heroic (160,000, H's heroic copy). Build spec:
 * docs/dungeons/razorfen-downs-rework.md "Glutton" (S:602-745, Build spec 719-745), rulings 18-20; HANDOFF s3.5 D4,
 * rules 116 and 117, s3.6, s3.9 row 6, s7 #11 A, #18 A, #19 A, #24 B, #32 A, #34 A, s10. Bound by apps/dbc-tools
 * source/npcs/razorfen_downs/glutton.py (S0's binding, his spells, the five corpses 301982-301986 and the Bile stalker
 * 301987); numbers and rules in GluttonLogic.h; health RazorfenDownsRework.h Health::kGlutton.
 *
 *   Leftovers   out of combat he lays his corpses on kGluttonCorpses in a random kind order (one of each kind);
 *               heroic adds two repeats of two different kinds, each lying beside its twin (s7 #24 B). Each is a
 *               KIT_HELPER unit (not selectable, not attackable, never a pick) on stand state DEAD; the dies-on-spawn
 *               fallback (s7 #32 A) is Tune::kCorpsesDieOnSpawn or `.dbtest rfd glutton corpselook die`. All of them
 *               live in one field (`_leftovers` and `_corpses`, rule 116), despawned and re-laid on every reset.
 *   Feeding     the emote (line 2) at 22 s, then every 25 s (heroic 18 s; VERY hungry below 20%, line 3: 12 s / 9 s).
 *               From the emote the bot tank parks him by the best-ranked corpse left (tag 1121, rule 117); 3 s
 *               later he walks to the NEAREST corpse (RazorfenDownsKit::Feast), eats it for 4 s (the meal look and
 *               the meal emote, lines 4-8), heals 5% and gains its kind for the fight. No corpse left: he names the
 *               nearest player (line 9, the On the Menu mark, the bots pre-heal it to 95%, P8) and 3 s later bites
 *               them for 40% (heroic 80%), heals 5% and yells (line 10); heroic adds a Fattened stack (+10%, no cap,
 *               ruling 20) and grows (the visual cap 1.3).
 *   Eaten       from the first meal, one dodged ability every 8 s (heroic 6 s) in the order eaten, each 30% / 50%,
 *               Weakened, on a 2 s warning: Gore (Quilguard; a 4 yd lane at the farthest player, he runs it, tag
 *               1125; a second helping runs a second lane), Frost Breath (Frostweaver; a 2 s bar, a 15 yd frontal
 *               sparing his target, tag 1126; a second helping widens it to 90 degrees), Venom Spit (Tomb Fiend; 5
 *               yd circles under two random players, the tank included, tag 1127; a second helping throws a second
 *               volley as the first lands). Ravenous (Ghoul, +30% attack speed) and Thick Hide (Boar, 15% less
 *               damage taken) are stacks on him from the meal.
 *   Bile        from 10 s every 15 s (heroic 12 s): a random player, the tank included, carries a 4 yd circle for
 *               2 s (tag 1122; the bots stand on a corpse to spoil or go to the wall). At the landing the others
 *               inside take 30% / 50% and Weakened; the carrier is spared, but the pool it leaves ticks 2% a second
 *               for the fight from that moment (s7 #11 A, tag 1124). A corpse the landing reaches dissolves.
 *   Cloud       Disease Cloud on him from his reset: 1% every 3 s to every fight player within 5 yd.
 *
 * Every firing logs one INFO line "razorfen-downs-build glutton <mechanic> ..." (LogFiring); `.dbtest rfd glutton
 * <subcommand>` fires one (feed, bile, gore, breath, spit, ability), `state` prints the fight and `corpselook` sets
 * the corpses' look for the next lay.
 *
 * Mirrored stock code (AGENTS.md credit rule): the walk's stand-still (REACT_PASSIVE, the target cleared, then
 * resetAttackTimer, REACT_AGGRESSIVE and the victim again) follows AzerothCore's boss_lurker_below.cpp
 * (src/server/scripts/Outland/CoilfangReservoir/SerpentShrine), authors Andrew (Nyeriah)
 * <47818697+Nyeriah@users.noreply.github.com> (a84a56536d and later) and Dan (elthehablo) (8ea3d81d69), as BFD's
 * Ghamoo-ra did.
 */

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitBarLatch.h"
#include "GluttonLogic.h"
#include "InstanceScript.h"
#include "Map.h"
#include "MechanicDescriptor.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "RazorfenDownsKit.h"
#include "RazorfenDownsRework.h"
#include "RazorfenDownsShared.h"
#include "RazorfenDownsTestCommand.h"
#include "ScriptedCreature.h"
#include "SpellInfo.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <initializer_list>
#include <optional>
#include <string>
#include <vector>

using namespace Acore::ChatCommands;
using namespace RazorfenDownsRework;
using namespace Glutton;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;

namespace
{
    uint32 constexpr kSlayCooldownMs = 5000;

    // `.dbtest rfd glutton corpselook stand|die`: the look of the next lay (s7 #32 A's fallback without a rebuild).
    bool sCorpsesDie = Tune::kCorpsesDieOnSpawn;

    Milliseconds Ms(uint32 ms)
    {
        return Milliseconds(ms);
    }

    bool CountsAsPlayer(Player const* player)
    {
        return player && player->IsInWorld() && player->IsAlive() && !player->IsGameMaster();
    }

    DungeonKit::BarSpec constexpr kBreathBar{ .spell = SPELL_FROST_BREATH, .tag = BAR_FROST_BREATH,
        .name = "frost-breath", .retryMs = Tune::kRetryMs };

    enum class FeedState : uint8
    {
        Idle,
        Warned,     // the emote: the pick in kFeedWarnMs (the bots' park meanwhile)
        Eating,     // the Feast runs (the walk and the 4 s meal)
        Biting,     // no corpse: the mark, the bite in kFeedWarnMs
    };

    char const* FeedName(FeedState state)
    {
        switch (state)
        {
            case FeedState::Warned:
                return "warned";
            case FeedState::Eating:
                return "eating";
            case FeedState::Biting:
                return "biting";
            default:
                return "idle";
        }
    }
}

// Glutton 8567 (and the heroic copy)
struct boss_glutton_rework : public BossAI
{
    explicit boss_glutton_rework(Creature* creature)
        : BossAI(creature, SLOT_GLUTTON), _arena(ArenaFor(SLOT_GLUTTON), LeashOptions(kKey)), _bars(kLogDungeon, kKey),
          _room(GluttonArena())
    {
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Encounter
    // ----------------------------------------------------------------------------------------------------------------
    void Reset() override
    {
        Cleanup("reset", false);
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

        Cleanup("pull", true);      // a `.dbtest` firing out of combat may have left something; the corpses stay
        if (!_laid)
            LayCorpses();
        _heroic = DungeonKit::IsHeroicMap(me);
        _engaged = true;
        _feedAt = Tune::kFeedFirstMs;
        _bileAt = Tune::kBileFirstMs;
        _cloudAt = Tune::kCloudTickMs;
        BossMechanics::EncounterOptions options;
        options.bossStateId = SLOT_GLUTTON;
        Mechanic::BeginEncounter(me, options);
        Mechanic::Describe(me, BossMechanics::Descriptor{});   // S: no kill order, no interrupt, no dispel
        _arena.Engage(me);
        OnBossPull(me, kKey);
        Talk(TEXT_AGGRO);
        Log("engage", Acore::StringFormat("heroic={} corpses={} who={}", _heroic ? 1 : 0, _corpses.size(),
            who ? who->GetName() : "-"));
    }

    void EnterEvadeMode(EvadeReason why) override
    {
        Log("evade", Acore::StringFormat("reason={} meals={} bites={} biles={} pools={} dissolved={}", uint32(why),
            _meals, _bites, _biles, _pools.size(), _dissolved));
        Cleanup("evade", false);
        _arena.Reset();
        BossAI::EnterEvadeMode(why);
        if (me->IsAlive())
            me->SetFullHealth();    // rule 47 (RB-71)
    }

    void JustDied(Unit* killer) override
    {
        LogFiring(me, kKey, "death", _now, Acore::StringFormat("killer={} meals={} bites={} biles={} pools={} "
            "dissolved={} left={}", killer ? killer->GetName() : "none", _meals, _bites, _biles, _pools.size(),
            _dissolved, _corpses.size()));
        _arena.Reset();
        _bars.Reset();
        BossAI::JustDied(killer);
        Cleanup("death", false);
        me->RemoveAurasDueToSpell(SPELL_DISEASE_CLOUD_LOOK);
    }

    void KilledUnit(Unit* victim) override
    {
        if (victim && victim->IsPlayer() && _now >= _slayAt)
        {
            Talk(TEXT_SLAY);
            _slayAt = _now + kSlayCooldownMs;
        }
    }

    // The corpses and the pool stalkers are scenery: never zoned into the fight (BossAI::JustSummoned would); the
    // SummonSets keep them.
    void JustSummoned(Creature* /*summon*/) override
    {
    }

    void SummonedCreatureDespawn(Creature* summon) override
    {
        if (!summon)
            return;
        _helpers.Remove(summon->GetGUID());
        if (_leftovers.Remove(summon->GetGUID()))
            ForgetCorpse(summon->GetGUID());
    }

    void MovementInform(uint32 type, uint32 id) override
    {
        BossAI::MovementInform(type, id);
        _charge.MovementInform(type, id);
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
            case ACTION_TEST_FEED:
                if (_feed == FeedState::Idle)
                    StartHungry(true);
                break;
            case ACTION_TEST_BILE:
                StartBile(true);
                break;
            case ACTION_TEST_GORE:
                FireGain(Gain::Gore);
                break;
            case ACTION_TEST_BREATH:
                FireGain(Gain::FrostBreath);
                break;
            case ACTION_TEST_SPIT:
                FireGain(Gain::VenomSpit);
                break;
            case ACTION_TEST_ABILITY:
                if (!_menu.Empty())
                    _abilityAt = _now;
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
            case DATA_TEST_CORPSES:
                return uint32(_corpses.size());
            case DATA_TEST_MEALS:
                return _meals;
            case DATA_TEST_BITES:
                return _bites;
            case DATA_TEST_POOLS:
                return uint32(_pools.size());
            default:
                return 0;
        }
    }

    // `.dbtest rfd glutton state`.
    std::string DescribeState() const
    {
        std::string menu;
        for (uint8 g = 0; g < kKindCount; ++g)
            if (uint32 const n = _menu.Helpings(Gain(g)))
                menu += Acore::StringFormat("{}{}x{}", menu.empty() ? "" : ",", GainName(Gain(g)), n);
        std::string left;
        for (CorpseRec const& c : _corpses)
            left += Acore::StringFormat("{}{}{}", left.empty() ? "" : ",", KindName(c.kind), c.twin ? "(twin)" : "");
        std::optional<Gain> const next = _menu.Peek();
        return Acore::StringFormat("engaged={} heroic={} now={} feed={} very={} | feed in {} bile in {} ability in {} "
            "next={} | menu=[{}] corpses=[{}] | meals={} bites={} fattened={} biles={} pools={} dissolved={} "
            "gores={} breaths={} spits={} look={}", _engaged ? 1 : 0, _heroic ? 1 : 0, _now, FeedName(_feed),
            _veryHungry ? 1 : 0, Until(_feedAt), Until(_bileAt), _abilityAt ? Until(_abilityAt) : std::string("-"),
            next ? GainName(*next) : "-", menu, left, _meals, _bites, DungeonKit::Stacks(me, SPELL_FATTENED), _biles,
            _pools.size(), _dissolved, _gores, _breaths, _spits, sCorpsesDie ? "die" : "stand");
    }

    void UpdateAI(uint32 diff) override
    {
        RazorfenDownsRework::NoAssist(me);      // rule 29, LESSONS L1: every tick, before UpdateVictim
        if (!me->IsInCombat())
            Idle();
        if (!UpdateVictim())
            return;
        if (!_arena.Update(me, diff))
            return;     // off the arena, or nobody on it for 10 s: evading
        if (!_engaged)
            return;

        _now += diff;
        if (auto r = _bars.Check(me))      // every tick (rule 86)
            OnBarEnded(*r);

        if (!_veryHungry && VeryHungry(me->GetHealthPct()))
            GoVeryHungry();
        if (_now >= _cloudAt)
            DiseaseCloud();
        if (_now >= _bileAt)
            StartBile(false);
        UpdateSpit();
        UpdateGore(diff);
        UpdateFeeding(diff);
        UpdateAbilities();

        if (_feed != FeedState::Eating && !GoreBusy() && !_bars.Busy(me) && !me->HasReactState(REACT_PASSIVE))
            DoMeleeAttackIfReady();
    }

private:
    struct CorpseRec
    {
        ObjectGuid guid;
        CorpseKind kind = CorpseKind::Quilguard;
        Position at;
        bool twin = false;
    };

    struct PoolRec
    {
        MechanicHandle handle;
        ObjectGuid stalker;
        Position at;
    };

    // ---- logs ------------------------------------------------------------------------------------------------------

    void Log(char const* mechanic, std::string const& detail = {}) const
    {
        LogFiring(me, kKey, mechanic, _now, Acore::StringFormat("hp={:.0f} {}", me->GetHealthPct(), detail));
    }

    std::string Until(uint32 at) const
    {
        return at > _now ? std::to_string(at - _now) : std::string("0");
    }

    // ---- picks ------------------------------------------------------------------------------------------------------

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

    Player* NearestPlayer() const
    {
        Player* best = nullptr;
        float bestYd = 0.f;
        for (Player* player : FightPlayers())
        {
            float const yd = me->GetDistance2d(player);
            if (!best || yd < bestYd)
            {
                best = player;
                bestYd = yd;
            }
        }
        return best;
    }

    static boss_glutton_rework* AIOf(Creature* boss)
    {
        if (!boss || !boss->IsAIEnabled)
            return nullptr;
        return dynamic_cast<boss_glutton_rework*>(boss->AI());
    }

    static boss_glutton_rework* From(Map* map, ObjectGuid guid)
    {
        return map ? AIOf(map->GetCreature(guid)) : nullptr;
    }

    BossMechanics::SpotBounds Bounds() const
    {
        return FloorBounds(SLOT_GLUTTON);
    }

    // ---- the leftovers (s7 #24 B, #32 A; rule 116) -----------------------------------------------------------------

    // Out of combat: the cloud on him, and the corpses once per reset (never once the slot is done).
    void Idle()
    {
        if (!me->IsAlive() || me->IsInEvadeMode())
            return;
        if (!me->HasAura(SPELL_DISEASE_CLOUD_LOOK))
            me->CastSpell(me, SPELL_DISEASE_CLOUD_LOOK, true);
        if (!_laid && SlotState(RfdInstance(me), SLOT_GLUTTON) != DungeonKit::State::Done)
            LayCorpses();
    }

    void LayCorpses()
    {
        _laid = true;
        bool const heroic = DungeonKit::IsHeroicMap(me);
        std::array<float, kKindCount - 1> draws{};
        for (float& d : draws)
            d = frand(0.f, 1.f);
        std::vector<CorpseCell> const cells = Layout(heroic, KindOrder(draws), Repeats(frand(0.f, 1.f),
            frand(0.f, 1.f)));
        std::string laid;
        for (std::size_t i = 0; i < cells.size(); ++i)
        {
            CorpseCell const& cell = cells[i];
            float z = cell.at.z;
            float const floor = me->GetMapHeight(cell.at.x, cell.at.y, cell.at.z + 2.f);
            if (floor > INVALID_HEIGHT && std::fabs(floor - cell.at.z) < 3.f)
                z = floor;
            Position const spot(cell.at.x, cell.at.y, z, frand(0.f, DungeonKit::kTwoPi));
            TempSummon* corpse = me->SummonCreature(CorpseEntry(cell.kind), spot, TEMPSUMMON_MANUAL_DESPAWN);
            if (!corpse)
            {
                Log("corpse-refused", Acore::StringFormat("kind={} cell={}", KindName(cell.kind), i));
                continue;
            }
            corpse->SetReactState(REACT_PASSIVE);
            if (sCorpsesDie)
            {
                corpse->SetCorpseDelay(Tune::kCorpseKeepSec);
                corpse->KillSelf(false);
            }
            else
                corpse->SetStandState(UNIT_STAND_STATE_DEAD);
            _leftovers.Add(corpse);
            CorpseRec rec;
            rec.guid = corpse->GetGUID();
            rec.kind = cell.kind;
            rec.at = spot;
            rec.twin = cell.twin;
            _corpses.push_back(rec);
            laid += Acore::StringFormat("{}{}{}", laid.empty() ? "" : ",", KindName(cell.kind), cell.twin ? "+" : "");
        }
        DungeonKit::LogMechanic(kLogDungeon, kKey, "corpses", Acore::StringFormat("heroic={} look={} laid=[{}]",
            heroic ? 1 : 0, sCorpsesDie ? "die" : "stand", laid));
    }

    CorpseRec const* FindCorpse(ObjectGuid guid) const
    {
        for (CorpseRec const& c : _corpses)
            if (c.guid == guid)
                return &c;
        return nullptr;
    }

    // Takes a corpse off the field (eaten or dissolved); the unit despawns.
    void RemoveCorpse(ObjectGuid guid)
    {
        ForgetCorpse(guid);
        _leftovers.Remove(guid);
        if (Creature* corpse = ObjectAccessor::GetCreature(*me, guid))
            corpse->DespawnOrUnsummon();
    }

    void ForgetCorpse(ObjectGuid guid)
    {
        auto it = std::find_if(_corpses.begin(), _corpses.end(), [guid](CorpseRec const& c)
        {
            return c.guid == guid;
        });
        if (it == _corpses.end())
            return;
        _corpses.erase(it);
    }

    std::vector<RazorfenDownsKit::FoodView> FoodViews() const
    {
        std::vector<RazorfenDownsKit::FoodView> views;
        for (CorpseRec const& c : _corpses)
        {
            RazorfenDownsKit::FoodView v;
            v.guid = c.guid.GetRawValue();
            v.at = { c.at.GetPositionX(), c.at.GetPositionY() };
            v.z = c.at.GetPositionZ();
            v.rank = BotRank(c.kind);
            Creature const* unit = ObjectAccessor::GetCreature(*me, c.guid);
            v.valid = unit && unit->IsInWorld();
            views.push_back(v);
        }
        return views;
    }

    // ---- Feeding ---------------------------------------------------------------------------------------------------

    void GoVeryHungry()
    {
        _veryHungry = true;
        Talk(TEXT_VERY_HUNGRY);
        uint32 const every = FeedEveryMs(_heroic, true);
        if (_feed == FeedState::Idle)
            _feedAt = std::min(_feedAt, _now + every);
        Log("very-hungry", Acore::StringFormat("every={} feed_in={}", every, Until(_feedAt)));
    }

    void UpdateFeeding(uint32 diff)
    {
        switch (_feed)
        {
            case FeedState::Idle:
                if (_now >= _feedAt)
                    StartHungry(false);
                return;
            case FeedState::Warned:
                if (_now >= _pickAt && !GoreBusy() && !_bars.Busy(me))
                    PickMeal();
                return;
            case FeedState::Eating:
                _feast.Update(me, diff);
                return;
            case FeedState::Biting:
                if (_now >= _biteAt)
                    Bite();
                return;
        }
    }

    // The emote: a corpse left, the warning and the bots' park; none, the bite's mark. `forced`: `.dbtest`, the
    // beat untouched.
    void StartHungry(bool forced)
    {
        if (!forced)
            _feedAt = NextDue(_feedAt, FeedEveryMs(_heroic, _veryHungry), _now);
        if (_corpses.empty())
        {
            MarkBite();
            return;
        }
        Talk(TEXT_HUNGRY);
        _feed = FeedState::Warned;
        _pickAt = _now + Tune::kFeedWarnMs;
        std::string parked = "-";
        if (RegisterPark())
            parked = KindName(_parkKind);
        Log("hungry", Acore::StringFormat("corpses={} park={} next_in={} forced={}", _corpses.size(), parked,
            Until(_feedAt), forced ? 1 : 0));
    }

    // P7, rule 117: a tank-only Park circle by the best-ranked corpse left, from the emote to the pick.
    bool RegisterPark()
    {
        CancelPark();
        std::vector<RazorfenDownsKit::FoodView> const views = FoodViews();
        std::optional<std::size_t> const best = BestCorpse(views, DungeonKit::PlaneOf(me));
        if (!best)
            return false;
        CorpseRec const& c = _corpses[*best];
        BossMechanics::Eligibility tankOnly;
        tankOnly.roles = BossMechanics::Role::Tank;
        MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(c.at), Tune::kParkRadiusYd,
            Ms(Tune::kFeedWarnMs + Tune::kParkLeadMs));
        if (!ref.IsValid())
            return false;
        ref.Park(me).NoTelegraph().Eligible(tankOnly).Within(Bounds()).Tag(TAG_PARK);
        _park = ref.Handle();
        _parkKind = c.kind;
        _parkAt = Vec2{ c.at.GetPositionX(), c.at.GetPositionY() };
        return true;
    }

    void CancelPark()
    {
        if (_park)
            Mechanic::Cancel(me, _park);
        _park = MechanicHandle();
        _parkAt.reset();
    }

    // Rule 117: the nearest corpse at the emote + 3 s (RazorfenDownsKit::PickFood; ties by the bots' rank), measured
    // from the parked tank when his victim stands in the park circle (RF-1 m3, MealPickFrom).
    void PickMeal()
    {
        std::optional<Vec2> const park = _parkAt;
        CancelPark();
        std::optional<Vec2> victim;
        if (Unit* v = me->GetVictim())
            victim = DungeonKit::PlaneOf(v);
        Vec2 const from = MealPickFrom(DungeonKit::PlaneOf(me), park, victim);
        std::vector<RazorfenDownsKit::FoodView> const views = FoodViews();
        std::optional<std::size_t> const pick = RazorfenDownsKit::PickFood(views, from);
        Creature* food = pick ? ObjectAccessor::GetCreature(*me, _corpses[*pick].guid) : nullptr;
        if (!food)
        {
            Log("meal-none", "every corpse went in the warning: he bites instead");
            MarkBite();
            return;
        }
        CorpseRec const rec = _corpses[*pick];
        StandStill();
        _mealRetried = false;
        if (!_feast.Begin(me, food, FeastSpec()))
        {
            Log("meal-refused", KindName(rec.kind));
            Resume();
            _feed = FeedState::Idle;
            return;
        }
        _feed = FeedState::Eating;
        Log("meal-pick", Acore::StringFormat("kind={} twin={} yd={:.1f} at=({:.1f}, {:.1f}) left={} from=({:.1f}, "
            "{:.1f})", KindName(rec.kind), rec.twin ? 1 : 0, me->GetDistance2d(food), rec.at.GetPositionX(),
            rec.at.GetPositionY(), _corpses.size(), from.x, from.y));
    }

    RazorfenDownsKit::FeastSpec FeastSpec() const
    {
        RazorfenDownsKit::FeastSpec spec;
        spec.tuning.mealMs = Tune::kMealMs;
        spec.tuning.healPct = Tune::kMealHealPct;
        spec.tuning.stackCap = 0;
        spec.tuning.reachYd = Tune::kMealReachYd;
        spec.tuning.approachMs = Tune::kMealApproachMs;
        spec.how = RazorfenDownsKit::FeastHow::BossWalks;
        spec.stackSpell = 0;                // the kind's gain is the script's (OnMeal)
        spec.logPrefix = kKey;
        spec.onArrive = [](Creature* boss, Creature* food)
        {
            if (boss_glutton_rework* ai = AIOf(boss))
                ai->OnMealArrive(food);
        };
        spec.onMeal = [](Creature* boss, Creature* food)
        {
            if (boss_glutton_rework* ai = AIOf(boss))
                ai->OnMeal(food);
        };
        spec.onFail = [](Creature* boss, ObjectGuid food)
        {
            if (boss_glutton_rework* ai = AIOf(boss))
                ai->OnMealFail(food);
        };
        return spec;
    }

    void OnMealArrive(Creature* food)
    {
        me->CastSpell(me, SPELL_MEAL_LOOK, true);
        if (CorpseRec const* rec = food ? FindCorpse(food->GetGUID()) : nullptr)
            Talk(MealText(rec->kind));
    }

    void OnMeal(Creature* food)
    {
        CorpseRec const* found = food ? FindCorpse(food->GetGUID()) : nullptr;
        if (!found)
        {
            Resume();
            _feed = FeedState::Idle;
            return;
        }
        CorpseRec const rec = *found;
        uint32 const helpings = _menu.Eat(rec.kind);
        Gain const gain = GainOf(rec.kind);
        uint32 stacks = 0;
        if (gain == Gain::Ravenous)
            stacks = DungeonKit::AddStacks(me, SPELL_RAVENOUS, 1, me);
        else if (gain == Gain::ThickHide)
            stacks = DungeonKit::AddStacks(me, SPELL_THICK_HIDE, 1, me);
        if (!_abilityAt)
            _abilityAt = _now + Tune::kAbilityEveryMs(_heroic);   // the 8 s beat from the first meal
        RemoveCorpse(rec.guid);
        ++_meals;
        Resume();
        _feed = FeedState::Idle;
        Log("meal", Acore::StringFormat("count={} kind={} gain={} helpings={} stacks={} actives={} left={} "
            "ability_in={}", _meals, KindName(rec.kind), GainName(gain), helpings, stacks, _menu.Actives(),
            _corpses.size(), Until(_abilityAt)));
    }

    // The walk timed out (the corpse still lies): he is placed beside it and eats once; the corpse went (Bile):
    // the nearest one left, or the bite.
    void OnMealFail(ObjectGuid foodGuid)
    {
        Creature* food = ObjectAccessor::GetCreature(*me, foodGuid);
        if (food && food->IsInWorld() && !_mealRetried)
        {
            _mealRetried = true;
            Position const at = food->GetPosition();
            me->NearTeleportTo(at.GetPositionX(), at.GetPositionY(), at.GetPositionZ(), me->GetAngle(&at));
            Log("meal-timeout", "placed beside the corpse");
            StandStill();
            if (_feast.Begin(me, food, FeastSpec()))
                return;
        }
        Log("meal-repick", Acore::StringFormat("gone={} left={}", food ? 0 : 1, _corpses.size()));
        Resume();
        _feed = FeedState::Warned;
        _pickAt = _now;         // the next tick picks again (or bites)
    }

    // No corpse left: the nearest player at the emote is on the menu (P8: the bots pre-heal the mark).
    void MarkBite()
    {
        Player* target = NearestPlayer();
        if (!target)
        {
            _feed = FeedState::Idle;
            Log("bite-none", "no player");
            return;
        }
        Talk(TEXT_HUNGRY_PLAYER, target);
        me->CastSpell(target, SPELL_ON_THE_MENU, true);
        RazorfenDownsKit::PreHeal(me, SPELL_ON_THE_MENU, Tune::kPreHealPct);
        _biteTarget = target->GetGUID();
        _feed = FeedState::Biting;
        _biteAt = _now + Tune::kFeedWarnMs;
        Log("bite-mark", Acore::StringFormat("player={} tank={} next_in={}", target->GetName(),
            target == me->GetVictim() ? 1 : 0, Until(_feedAt)));
    }

    void Bite()
    {
        _feed = FeedState::Idle;
        RazorfenDownsKit::ClearPreHeal(me, SPELL_ON_THE_MENU);
        Player* target = ObjectAccessor::GetPlayer(*me, _biteTarget);
        if (target)
            target->RemoveAurasDueToSpell(SPELL_ON_THE_MENU, me->GetGUID());
        _biteTarget.Clear();
        if (!CountsAsPlayer(target) || !me->IsInCombatWith(target))
            target = NearestPlayer();
        if (!target)
            return;
        uint32 const fattened = DungeonKit::Stacks(me, SPELL_FATTENED);
        float const pct = BitePct(_heroic) * (1.f + float(Tune::kFattenedPct * fattened) / 100.f);
        int32 const amount = int32(DungeonKit::RefFlatOn(me, target, pct));
        if (amount > 0)
            me->CastCustomSpell(target, SPELL_BITE, &amount, nullptr, nullptr, true);
        uint32 const heal = RazorfenDownsKit::HealAmount(me->GetMaxHealth(), Tune::kBiteHealPct);
        if (heal && me->IsAlive())
            me->ModifyHealth(int32(heal));
        Talk(TEXT_BITE, target);
        uint32 stacks = fattened;
        if (_heroic)
        {
            stacks = DungeonKit::AddStacks(me, SPELL_FATTENED, 1, me, Tune::kFattenedMaxStacks);
            me->SetObjectScale(me->GetNativeObjectScale() * FattenedScale(stacks));
        }
        ++_bites;
        Log("bite", Acore::StringFormat("count={} player={} tank={} pct={:.0f} amount={} heal={} fattened={}",
            _bites, target->GetName(), target == me->GetVictim() ? 1 : 0, pct, amount, heal, stacks));
    }

    // ---- the walk's stand-still (after boss_lurker_below.cpp) -------------------------------------------------------

    void StandStill()
    {
        me->AttackStop();
        me->SetReactState(REACT_PASSIVE);
        me->SetTarget();
        me->GetMotionMaster()->Clear();
        me->StopMoving();
    }

    void Resume()
    {
        me->RemoveAurasDueToSpell(SPELL_MEAL_LOOK);
        if (!me->IsAlive())
            return;
        me->SetReactState(REACT_AGGRESSIVE);
        me->resetAttackTimer();
        if (Unit* victim = me->SelectVictim())
            AttackStart(victim);
    }

    // ---- the eaten abilities ---------------------------------------------------------------------------------------

    bool GoreBusy() const
    {
        return _goreMarked || _charge.Running();
    }

    void UpdateAbilities()
    {
        if (!_abilityAt || _now < _abilityAt || _feed == FeedState::Eating || GoreBusy() || _bars.Busy(me))
            return;
        std::optional<Gain> const gain = _menu.Peek();
        if (!gain)
        {
            _abilityAt = NextDue(_abilityAt, Tune::kAbilityEveryMs(_heroic), _now);
            return;
        }
        if (!FireGain(*gain))
        {
            _abilityAt = _now + Tune::kRetryMs;     // rule 15: again in 1 s, the same one
            return;
        }
        _menu.Advance();
        _abilityAt = NextDue(_abilityAt, Tune::kAbilityEveryMs(_heroic), _now);
    }

    // One eaten ability at its helpings (at least one: `.dbtest` fires an uneaten one once).
    bool FireGain(Gain gain)
    {
        uint32 const helpings = std::max<uint32>(1, _menu.Helpings(gain));
        switch (gain)
        {
            case Gain::Gore:
                if (GoreBusy() || _feed == FeedState::Eating)
                    return false;
                _goreLeft = GoreCount(helpings) - 1;
                return StartGore();
            case Gain::FrostBreath:
                return StartBreath(helpings);
            case Gain::VenomSpit:
                _spitLeft = SpitVolleys(helpings) - 1;
                return SpitVolley();
            default:
                return false;
        }
    }

    // Gore: a 4 yd lane at the farthest player (the first whose lane reaches, W24), 2 s on the spot, then he runs
    // it (LaneCharge).
    DungeonKit::LaneChargeSpec GoreSpec() const
    {
        DungeonKit::LaneChargeSpec spec;
        float const pct = Tune::kAbilityPct(_heroic);
        spec.strike.width = Tune::kGoreWidthYd;
        spec.strike.overrun = Tune::kGoreOverrunYd;
        spec.strike.warn = Ms(Tune::kAbilityWarnMs);
        spec.strike.pct = pct;
        spec.strike.tankPct = pct;
        spec.strike.school = SPELL_SCHOOL_NORMAL;
        spec.strike.spellId = SPELL_GORE_HIT;
        spec.strike.weakened = true;
        spec.strike.tag = TAG_GORE;
        spec.room = &_room;
        spec.rayYd = Tune::kGoreRayYd;
        spec.speed = Tune::kGoreSpeed;
        return spec;
    }

    bool StartGore()
    {
        std::vector<Player*> players = FightPlayers();
        std::sort(players.begin(), players.end(), [this](Player const* a, Player const* b)
        {
            return me->GetDistance2d(a) > me->GetDistance2d(b);
        });
        std::vector<Unit*> const cands(players.begin(), players.end());
        DungeonKit::LaneChargeSpec const spec = GoreSpec();
        DungeonKit::LanePlan plan;
        bool reached = false;
        Unit* aim = _charge.PickAim(me, cands, spec, plan, &reached);
        if (!aim)
        {
            _goreLeft = 0;
            Log("gore-none", "no valid lane (rule 15: again in 1 s)");
            return false;
        }
        MechanicHandle const handle = _charge.Mark(me, me, plan, spec);
        if (!handle)
        {
            _goreLeft = 0;
            Log("gore-refused", aim->GetName());
            return false;
        }
        Track(handle);
        StandStill();
        me->SetFacingTo(plan.bearing);
        _goreMarked = true;
        _goreLaunchAt = _now + Tune::kAbilityWarnMs;
        ++_gores;
        Log("gore", Acore::StringFormat("count={} aim={} tank={} dist={:.1f} lane={:.1f} reach={} clipped={} "
            "pct={:.0f} left={}", _gores, aim->GetName(), aim == me->GetVictim() ? 1 : 0, plan.aimDist, plan.length,
            reached ? 1 : 0, plan.clipped ? 1 : 0, spec.strike.pct, _goreLeft));
        return true;
    }

    void UpdateGore(uint32 diff)
    {
        if (_goreMarked && _now >= _goreLaunchAt)
        {
            _goreMarked = false;
            if (_charge.Launch(me))
                me->CastSpell(me, SPELL_GORE_LOOK, true);
            else
            {
                Log("gore-run-refused", "no plan");
                AfterGore(false);
                return;
            }
        }
        if (!_charge.Running())
            return;
        DungeonKit::ChargeStep const step = _charge.Update(me, diff);
        if (step == DungeonKit::ChargeStep::Arrived || step == DungeonKit::ChargeStep::TimedOut)
            AfterGore(step == DungeonKit::ChargeStep::TimedOut);
    }

    // The run ended: a second helping runs the next lane from where he stands; else he goes back to his target.
    void AfterGore(bool timedOut)
    {
        if (timedOut)
            Log("gore-timeout", "finished by a teleport to the lane's end");
        if (_goreLeft > 0)
        {
            --_goreLeft;
            if (StartGore())
                return;
        }
        if (_feed != FeedState::Eating)
            Resume();
    }

    // Frost Breath: a 2 s bar that must land (no kick), a 15 yd frontal sparing his target.
    bool StartBreath(uint32 helpings)
    {
        if (_bars.Busy(me) || GoreBusy() || _feed == FeedState::Eating)
            return false;
        if (Unit* victim = me->GetVictim())
            me->SetFacingToObject(victim);
        DungeonKit::BarStart const start = _bars.Start(me, me, kBreathBar);
        if (start != DungeonKit::BarStart::Started)
        {
            Log("breath-refused", Acore::StringFormat("start={}", uint32(start)));
            return false;
        }
        float const pct = Tune::kAbilityPct(_heroic);
        float const deg = BreathDeg(helpings);
        MechanicRef ref = Mechanic::Cone(me, me, deg, Tune::kBreathYd, Ms(Tune::kBreathCastMs),
            BossMechanics::TankExempt::Yes);
        if (ref.IsValid())
        {
            ref.Damage(pct).TankDamage(pct).School(SPELL_SCHOOL_FROST).Spell(SPELL_FROST_BREATH_HIT).Weakened()
                .Within(Bounds()).Tag(TAG_BREATH);
            Track(ref.Handle());
        }
        ++_breaths;
        Log("breath", Acore::StringFormat("count={} deg={:.0f} helpings={} pct={:.0f} drawn={}", _breaths, deg,
            helpings, pct, ref.IsValid() ? 1 : 0));
        return true;
    }

    // Venom Spit: 5 yd circles under two random players (the tank included, s7 #34 A).
    bool SpitVolley()
    {
        std::vector<Player*> const targets = DungeonKit::PickPlayers(me, RandomPlayerRule(), Tune::kSpitPerVolley);
        if (targets.empty())
        {
            _spitLeft = 0;
            Log("spit-none", "no player");
            return false;
        }
        float const pct = Tune::kAbilityPct(_heroic);
        std::string names;
        for (Player* target : targets)
        {
            Position const at = target->GetPosition();
            MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(at), Tune::kSpitRadiusYd,
                Ms(Tune::kAbilityWarnMs));
            if (!ref.IsValid())
                continue;
            ref.Damage(pct).TankDamage(pct).School(SPELL_SCHOOL_NATURE).Spell(SPELL_VENOM_SPIT_HIT).Weakened()
                .Within(Bounds()).Tag(TAG_SPIT);
            Track(ref.Handle());
            me->CastSpell(target, SPELL_VENOM_SPIT_LOOK, true);
            names += Acore::StringFormat("{}{}", names.empty() ? "" : ",", target->GetName());
        }
        _spitAt = _now + Tune::kAbilityWarnMs;
        ++_spits;
        Log("spit", Acore::StringFormat("count={} players=[{}] pct={:.0f} volleys_left={}", _spits, names, pct,
            _spitLeft));
        return true;
    }

    // A second helping: the next volley as the first lands.
    void UpdateSpit()
    {
        if (_spitLeft == 0 || _now < _spitAt)
            return;
        --_spitLeft;
        SpitVolley();
    }

    // ---- Bile (s7 #11 A) -------------------------------------------------------------------------------------------

    void StartBile(bool forced)
    {
        if (!forced)
            _bileAt = NextDue(_bileAt, Tune::kBileEveryMs(_heroic), _now);
        Player* target = RandomPlayer(me);
        if (!target)
        {
            Log("bile-none", "no player");
            return;
        }
        RazorfenDownsKit::CarriedDropSpec spec;
        spec.radiusYd = Tune::kBileRadiusYd;
        spec.carryMs = Tune::kBileCarryMs;
        spec.room = GluttonArena();
        spec.edge = true;
        spec.away = true;
        spec.bounds = Bounds();
        spec.color = BossMechanics::Color::Green;
        spec.tag = TAG_BILE;
        // The bots: onto a corpse to spoil (the boss data's ranking), off the ones to keep; none: the wall.
        std::vector<Position> spoil;
        std::vector<Position> keep;
        for (CorpseRec const& c : _corpses)
            (ToSpoil(c.kind) ? spoil : keep).push_back(c.at);
        if (!spoil.empty())
            RazorfenDownsKit::PreferPoints(spec, spoil, Tune::kBilePreferYd);
        if (!keep.empty())
            RazorfenDownsKit::AvoidPoints(spec, keep, Tune::kBileAvoidYd);
        MechanicRef ref = RazorfenDownsKit::CarriedDrop(me, target, spec);
        if (!ref.IsValid())
        {
            Log("bile-refused", target->GetName());
            return;
        }
        float const pct = Tune::kBilePct(_heroic);
        Map* map = me->GetMap();
        ObjectGuid const bossGuid = me->GetGUID();
        ObjectGuid const carrier = target->GetGUID();
        uint32 const gen = _generation;
        ref.Damage(pct).TankDamage(pct).School(SPELL_SCHOOL_NATURE).Spell(SPELL_BILE_HIT).Weakened()
            .OnResolve([map, bossGuid, carrier, gen](BossMechanics::ResolveResult const& result)
            {
                if (boss_glutton_rework* ai = From(map, bossGuid))
                    if (ai->_generation == gen)
                        ai->BileLanded(carrier, uint32(result.hits.size()));
            });
        Track(ref.Handle());
        me->CastSpell(target, SPELL_BILE_MARK, true);
        Talk(TEXT_BILE, target);
        ++_biles;
        Log("bile", Acore::StringFormat("count={} carrier={} tank={} pct={:.0f} spoil={} keep={} forced={}", _biles,
            target->GetName(), target == me->GetVictim() ? 1 : 0, pct, spoil.size(), keep.size(), forced ? 1 : 0));
    }

    // The landing: the vomit at the carrier, the corpses in reach dissolve, the pool for the fight.
    void BileLanded(ObjectGuid carrier, uint32 hits)
    {
        Player* who = ObjectAccessor::GetPlayer(*me, carrier);
        if (!who || !who->IsInWorld() || who->GetMap() != me->GetMap())
        {
            Log("bile-lost", "the carrier left");
            return;
        }
        who->RemoveAurasDueToSpell(SPELL_BILE_MARK, me->GetGUID());
        Position const at = who->GetPosition();
        if (me->IsAlive())
            me->CastSpell(who, SPELL_BILE_LOOK, true);

        std::vector<ObjectGuid> gone;
        for (CorpseRec const& c : _corpses)
            if (Dissolves({ at.GetPositionX(), at.GetPositionY() }, { c.at.GetPositionX(), c.at.GetPositionY() }))
                gone.push_back(c.guid);
        std::string dissolved;
        for (ObjectGuid const& guid : gone)
        {
            if (CorpseRec const* c = FindCorpse(guid))
                dissolved += Acore::StringFormat("{}{}", dissolved.empty() ? "" : ",", KindName(c->kind));
            RemoveCorpse(guid);
            ++_dissolved;
        }
        AddPool(at);
        Log("bile-land", Acore::StringFormat("carrier={} at=({:.1f}, {:.1f}) hits={} dissolved=[{}] left={} "
            "pools={}", who->GetName(), at.GetPositionX(), at.GetPositionY(), hits, dissolved, _corpses.size(),
            _pools.size()));
    }

    void AddPool(Position const& at)
    {
        while (_pools.size() >= Tune::kPoolCap)
        {
            Log("pool-capped", Acore::StringFormat("max={}", Tune::kPoolCap));
            EndPool(_pools.front());
            _pools.erase(_pools.begin());
        }
        MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(at), Tune::kBileRadiusYd, Ms(Tune::kPoolTickMs));
        if (!ref.IsValid())
        {
            Log("pool-refused");
            return;
        }
        float const pct = Tune::kPoolPct;
        ref.Persistent(Ms(Tune::kPoolLifeMs), Ms(Tune::kPoolTickMs)).Damage(pct).TankDamage(pct)
            .School(SPELL_SCHOOL_NATURE).Spell(SPELL_BILE_POOL_HIT).Crossable().Within(Bounds())
            .Color(BossMechanics::Color::Green).Tag(TAG_POOL);
        PoolRec rec;
        rec.handle = ref.Handle();
        rec.at = at;
        if (TempSummon* look = me->SummonCreature(NPC_GLUTTON_BILE_STALKER, at, TEMPSUMMON_MANUAL_DESPAWN))
        {
            look->SetReactState(REACT_PASSIVE);
            look->CastSpell(look, SPELL_BILE_POOL_LOOK, true);
            _helpers.Add(look);
            rec.stalker = look->GetGUID();
        }
        _pools.push_back(rec);
    }

    void EndPool(PoolRec const& rec)
    {
        if (rec.handle)
            Mechanic::Cancel(me, rec.handle);
        if (Creature* look = ObjectAccessor::GetCreature(*me, rec.stalker))
            look->DespawnOrUnsummon();
    }

    // ---- Disease Cloud ---------------------------------------------------------------------------------------------

    void DiseaseCloud()
    {
        _cloudAt = NextDue(_cloudAt, Tune::kCloudTickMs, _now);
        for (Player* player : FightPlayers())
        {
            if (!me->IsWithinDistInMap(player, Tune::kCloudYd))
                continue;
            int32 const amount = int32(DungeonKit::RefFlatOn(me, player, Tune::kCloudPct));
            if (amount > 0)
                me->CastCustomSpell(player, SPELL_DISEASE_CLOUD_HIT, &amount, nullptr, nullptr, true);
        }
    }

    // ---- the latch's result (rule 86) -------------------------------------------------------------------------------

    void OnBarEnded(DungeonKit::BarResult const& r)
    {
        if (r.tag != BAR_FROST_BREATH)
            return;
        if (!r.Landed() && r.end != DungeonKit::BarEnd::Died)
            Log("breath-lost", Acore::StringFormat("end={} (the frontal lands anyway)", uint32(r.end)));
    }

    // ---- bookkeeping, cleanup ---------------------------------------------------------------------------------------

    void Track(MechanicHandle handle)
    {
        PruneTracked(_live, _now);
        if (handle)
            _live.push_back({ handle, _now });
    }

    void ClearPlayers()
    {
        if (Map* map = me->GetMap())
            for (auto const& ref : map->GetPlayers())
                if (Player* player = ref.GetSource())
                {
                    player->RemoveAurasDueToSpell(SPELL_ON_THE_MENU);
                    player->RemoveAurasDueToSpell(SPELL_BILE_MARK);
                }
    }

    // RB-1: everything of the pull in one place: the bar, the lane and the run, the feast and the walk, the registry
    // handles, the park, the pools and their stalkers, the pre-heal, the stacks, the looks, the marks on the
    // players, the scale, the clocks and the counters. `keepCorpses` (the pull): the corpses stay; otherwise the field
    // (rule 116) is despawned, cleared and laid again out of combat.
    void Cleanup(char const* why, bool keepCorpses)
    {
        bool const was = _engaged;
        ++_generation;
        if (me->IsAlive())
            _bars.Cancel(me);
        _bars.Reset();
        _charge.Stop(me);
        _feast.Stop();
        CancelPark();
        for (Tracked<MechanicHandle> const& tracked : _live)
            Mechanic::Cancel(me, tracked.handle);
        _live.clear();
        for (PoolRec const& pool : _pools)
            if (pool.handle)
                Mechanic::Cancel(me, pool.handle);
        _pools.clear();
        _helpers.DespawnAll(me);
        if (!keepCorpses)
        {
            _leftovers.DespawnAll(me);
            _corpses.clear();
            _laid = false;
        }
        RazorfenDownsKit::ClearPreHeal(me, SPELL_ON_THE_MENU);
        bool const fat = me->HasAura(SPELL_FATTENED);
        for (uint32 spell : { SPELL_MEAL_LOOK, SPELL_RAVENOUS, SPELL_THICK_HIDE, SPELL_FATTENED })
            me->RemoveAurasDueToSpell(spell);
        if (fat)
            me->SetObjectScale(me->GetNativeObjectScale());
        if (me->IsAlive() && me->HasReactState(REACT_PASSIVE))
            me->SetReactState(REACT_AGGRESSIVE);
        ClearPlayers();
        _menu.Reset();
        _feed = FeedState::Idle;
        _parkKind = CorpseKind::Quilguard;
        _biteTarget.Clear();
        _engaged = false;
        _veryHungry = false;
        _mealRetried = false;
        _goreMarked = false;
        _now = 0;
        _feedAt = 0;
        _pickAt = 0;
        _biteAt = 0;
        _bileAt = 0;
        _abilityAt = 0;
        _goreLaunchAt = 0;
        _spitAt = 0;
        _cloudAt = 0;
        _slayAt = 0;
        _goreLeft = 0;
        _spitLeft = 0;
        _meals = 0;
        _bites = 0;
        _biles = 0;
        _dissolved = 0;
        _gores = 0;
        _breaths = 0;
        _spits = 0;
        if (was)
            DungeonKit::LogMechanic(kLogDungeon, kKey, "cleanup", why);
    }

    DungeonKit::ArenaGuard _arena;
    DungeonKit::BarLatch _bars;
    RazorfenDownsShared::LaneCharge _charge;
    RazorfenDownsKit::Feast _feast;
    RazorfenDownsShared::SummonSet _leftovers;      // the corpses (rule 116: the one field, with _corpses)
    RazorfenDownsShared::SummonSet _helpers;        // the pool stalkers
    DungeonKit::Arena _room;                        // Gore's room clip
    Menu _menu;
    std::vector<CorpseRec> _corpses;
    std::vector<PoolRec> _pools;
    std::vector<Tracked<MechanicHandle>> _live;     // the fight's registry handles, pruned at kTrackKeepMs
    MechanicHandle _park;
    CorpseKind _parkKind = CorpseKind::Quilguard;
    std::optional<Vec2> _parkAt;            // the parked corpse while the park is live (RF-1 m3)
    FeedState _feed = FeedState::Idle;
    ObjectGuid _biteTarget;
    uint32 _now = 0;                        // ms since the pull: every timer of the fight
    uint32 _feedAt = 0;
    uint32 _pickAt = 0;
    uint32 _biteAt = 0;
    uint32 _bileAt = 0;
    uint32 _abilityAt = 0;                  // 0: no meal yet
    uint32 _goreLaunchAt = 0;
    uint32 _spitAt = 0;
    uint32 _cloudAt = 0;
    uint32 _slayAt = 0;
    uint32 _goreLeft = 0;                   // lanes still to run (a second helping)
    uint32 _spitLeft = 0;                   // volleys still to throw (a second helping)
    uint32 _meals = 0;
    uint32 _bites = 0;
    uint32 _biles = 0;
    uint32 _dissolved = 0;
    uint32 _gores = 0;
    uint32 _breaths = 0;
    uint32 _spits = 0;
    uint32 _generation = 0;                 // a landing from an older pull is dropped
    bool _heroic = false;
    bool _engaged = false;
    bool _laid = false;
    bool _veryHungry = false;
    bool _mealRetried = false;
    bool _goreMarked = false;
};

// ---------------------------------------------------------------------------------------------------------------------
// `.dbtest rfd glutton <subcommand>`
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    boss_glutton_rework* GluttonAI(ChatHandler* handler)
    {
        Creature* boss = RazorfenDownsTest::FindBoss(handler, NPC_GLUTTON);
        if (!boss)
            return nullptr;
        auto* ai = boss->IsAIEnabled ? dynamic_cast<boss_glutton_rework*>(boss->AI()) : nullptr;
        if (!ai)
            handler->SendErrorMessage("Glutton does not run boss_glutton_rework.");
        return ai;
    }

    bool Fire(ChatHandler* handler, int32 action, char const* what)
    {
        boss_glutton_rework* ai = GluttonAI(handler);
        if (!ai)
            return false;
        if (!ai->GetData(DATA_TEST_ENGAGED))
        {
            handler->SendErrorMessage("Glutton is not in combat: pull him first.");
            return false;
        }
        ai->DoAction(action);
        handler->PSendSysMessage("glutton {}: fired. {}", what, ai->DescribeState());
        return true;
    }

    bool HandleInfo(ChatHandler* handler)
    {
        return RazorfenDownsTest::ShowBossInfo(handler, Glutton::kEntry, SLOT_GLUTTON);
    }

    bool HandleState(ChatHandler* handler)
    {
        boss_glutton_rework* ai = GluttonAI(handler);
        if (!ai)
            return false;
        handler->PSendSysMessage("glutton: {}", ai->DescribeState());
        return true;
    }

    bool HandleFeed(ChatHandler* handler) { return Fire(handler, ACTION_TEST_FEED, "feed (when not feeding)"); }
    bool HandleBile(ChatHandler* handler) { return Fire(handler, ACTION_TEST_BILE, "bile"); }
    bool HandleGore(ChatHandler* handler) { return Fire(handler, ACTION_TEST_GORE, "gore"); }
    bool HandleBreath(ChatHandler* handler) { return Fire(handler, ACTION_TEST_BREATH, "frost breath"); }
    bool HandleSpit(ChatHandler* handler) { return Fire(handler, ACTION_TEST_SPIT, "venom spit"); }
    bool HandleAbility(ChatHandler* handler) { return Fire(handler, ACTION_TEST_ABILITY, "the next eaten ability"); }

    // The corpses' look for the next lay (s7 #32 A): `stand` (stand state DEAD) or `die` (killed on spawn, the
    // corpse kept). The next reset lays them with it.
    bool HandleCorpseLook(ChatHandler* handler, std::string mode)
    {
        if (mode == "stand")
            sCorpsesDie = false;
        else if (mode == "die")
            sCorpsesDie = true;
        else
        {
            handler->SendErrorMessage("corpselook: stand or die.");
            return false;
        }
        handler->PSendSysMessage("glutton corpselook: {} from the next reset (evade him or respawn him to see it).",
            sCorpsesDie ? "die" : "stand");
        return true;
    }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info",       HandleInfo,       SEC_GAMEMASTER, Console::No },
            { "state",      HandleState,      SEC_GAMEMASTER, Console::No },
            { "feed",       HandleFeed,       SEC_GAMEMASTER, Console::No },
            { "bile",       HandleBile,       SEC_GAMEMASTER, Console::No },
            { "gore",       HandleGore,       SEC_GAMEMASTER, Console::No },
            { "breath",     HandleBreath,     SEC_GAMEMASTER, Console::No },
            { "spit",       HandleSpit,       SEC_GAMEMASTER, Console::No },
            { "ability",    HandleAbility,    SEC_GAMEMASTER, Console::No },
            { "corpselook", HandleCorpseLook, SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_glutton_rework()
{
    RegisterDungeonReworkCreatureAI(boss_glutton_rework, RazorfenDownsRework::kInstanceScriptName);
    RazorfenDownsTest::RegisterBoss(kKey, TestCommands());
}
