/*
 * mod-dungeon-bosses, Zul'Gurub D2H: High Priest Venoxis's hard mode, Serenity (heroic only; SPEC docs/dungeons/
 * zul-gurub-rework.md "## High Priest Venoxis", "### Hard mode", VX11-VX13, rulings 55-60; HANDOFF section 3.7.2, rule
 * 32). It fights on D2's AI (boss_venoxis_rework) through VenoxisFight.h and never edits it. Every number is
 * VenoxisHardModeLogic.h's.
 *
 *   The trigger      S0's: one player's offering at the altar of Hethiss (heroic only, never a bot), latched by the
 *                    instance at the pull (the frame's HardMode()), the loot bit at the pull, the kill slot at the
 *                    kill. D2 asks the factory registered here for one Serenity per hard mode pull: the heroic's seven
 *                    mechanics at 357,000 per player, the hard enrage at 8:30 (EnrageMs). One INFO line on arming.
 *   Growth           ruling 57: every cloud and pool (the priest's clouds, Caustic Fire's pools, the spills, the acid
 *                    pools) gains 1 yd every 10 s from its landing, capped at 20 yd (rule 26); grown pools wear the
 *                    nature disc at their radius on their stalker (D2's fog stays at the middle)
 *   VX11 the Molt    the kill is the molt: the first lethal hit is clamped (LethalGuard) and, once he is the snake, a
 *                    4 s bar ("Ssserenity...at lassst!", then the emote) holds D2's kit; Hethiss rises as the great
 *                    serpent (the cobra at object scale 2, section 7 #28 A) at 40%, and the spirit of Venoxis stands
 *                    with the raid. No cleanse: the raid keeps its Venom. The second death is real
 *   VX12 Acid Splash every 40 s after the Molt, a 4 s bar: 30% Nature and 2 Venom to everyone fighting; a pool where he
 *                    stands (D2's set, growing); a serpent pack (1 per 5); a stack of Wrath of Hethiss (+25% damage
 *                    done) and Poison Nova 2 s sooner, each time (floor 2 s, 20 stacks: past any fight)
 *   VX13 Blessing    every 20 s after the Molt (landings 10 s off the Splashes): the spirit marks a random fighting
 *                    player (5 s, raid emote); they become the Holy Nova: 40% Holy to everyone within 12 yd, all their
 *                    Venom gone, every pool it touches burned away (no holy ground), and Hethiss heals 10% of his
 *                    full health times the share of the raid inside (ruling 60). Bots: a Stack on them for 4 or more
 *                    Venom, the circle carried to a pool's edge (the drop rule) that the rest keep out of
 *
 * Poison Nova, Caustic Fire, Venom Spit and the serpents go on as D2's snake. `.dbtest zg venoxishm <subcommand>`
 * fires one mechanic now (the table at the end). Every firing logs one INFO line "zg venoxis hm-<mechanic> ..." with
 * his health percent (rule 40).
 */

#include "BossMechanics.h"
#include "Chat.h"
#include "ChatCommand.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "InstanceScript.h"
#include "Map.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "SpellAuras.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include "VenoxisFight.h"
#include "VenoxisHardModeLogic.h"
#include "VenoxisLogic.h"
#include "ZulGurubKit.h"
#include "ZulGurubRework.h"
#include "ZulGurubTestCommand.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <vector>

using namespace Acore::ChatCommands;
using namespace ZulGurubRework;
using namespace ZgVenoxisHardMode;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;
using ZgVenoxis::CloudView;
using ZgVenoxis::VenoxisFight;
using ZgVenoxis::VenoxisHardMode;

static_assert(Tune::kCloudBaseRadiusYd == ZgVenoxis::Tune::kCloudRadiusYd, "the growth starts at D2's cloud radius");
static_assert(Tune::kHealthPerPlayer >= ZgVenoxis::Tune::kHeroicHealthPerPlayer, "hard mode at least heroic");
static_assert(Tune::kBlessingPct >= ZgVenoxis::Tune::kHeroicNovaPct, "the Blessing hits at least the heroic Nova");
static_assert(kFirstText > ZgVenoxis::kLastText, "D2H's texts follow D2's");

namespace
{
    uint32 constexpr kNever = std::numeric_limits<uint32>::max();
    // The bars skip the GCD and the school lockout like D2's Holy Nova (nothing of his is kickable).
    TriggerCastFlags constexpr kBarCastFlags = TRIGGERED_IGNORE_GCD;

    char const* PhaseName(bool molting, bool serene)
    {
        return serene ? "serenity" : molting ? "molt" : "venoxis";
    }

    std::string Until(uint32 at, uint32 now)
    {
        if (at == kNever)
            return "-";
        return at > now ? std::to_string((at - now) / 1000) + "s" : std::string("now");
    }

    // The Blessing in flight: its target, its landing and the bots' two shapes.
    struct Blessing
    {
        ObjectGuid target;
        uint32 landAt = 0;
        MechanicHandle stack;
        MechanicHandle out;
    };
}

// ---- Serenity: one per hard mode pull (VenoxisFight.h) -------------------------------------------------------------

class venoxis_serenity : public VenoxisHardMode
{
public:
    void OnEngage(VenoxisFight& fight) override
    {
        _lethal.Arm();
        _tankSpot = Position(ZgVenoxis::kBestDisc.x, ZgVenoxis::kBestDisc.y, ZgVenoxis::kShelfFloorZ);   // D2's park
        // Rule 32: the one line on arming (the pull line carries hardmode=1 too).
        fight.Log("hm-armed", Acore::StringFormat("serenity health_per_player={} enrage={}s grow={:.0f}yd/{}s "
            "cap={:.0f}yd held={}", Tune::kHealthPerPlayer, Tune::kEnrageMs / 1000, Tune::kGrowStepYd,
            Tune::kGrowStepMs / 1000, Tune::kPoolMaxRadiusYd, fight.Held()));
    }

    uint32 EnrageMs(VenoxisFight const& /*fight*/) const override { return Tune::kEnrageMs; }

    // VX11: the first lethal hit is the molt. Clamped here, run from the update (never inside the damage handler).
    void OnDamageTaken(VenoxisFight& fight, Unit* /*attacker*/, uint32& damage) override
    {
        if (_serene)
            return;
        _lethal.Intercept(fight.Venoxis(), damage, [this]() { _moltPending = true; });
    }

    void OnSnake(VenoxisFight& fight) override
    {
        if (_moltPending && _moltEndsAt == kNever)
            StartMolt(fight, "snake");
    }

    void OnUpdate(VenoxisFight& fight, uint32 /*diff*/) override
    {
        uint32 const now = fight.FightMs();
        if (!_serene)
        {
            if (_moltPending && _moltEndsAt == kNever && fight.CurrentPhase() == ZgVenoxis::Phase::Snake)
                StartMolt(fight, "health");
            if (_moltEndsAt != kNever && now >= _moltEndsAt)
                EndMolt(fight);
            return;
        }
        if (_blessing && now >= _blessing->landAt)
            LandBlessing(fight);
        if (_splashEndsAt != kNever && now >= _splashEndsAt)
            ResolveSplash(fight);
        if (now >= _blessingAt)
        {
            if (MarkBlessing(fight, false))
                _blessingAt += Tune::kBlessingEveryMs;
            else
                _blessingAt = now + Tune::kRetryMs;
        }
        if (now >= _splashAt && _splashEndsAt == kNever)
        {
            if (StartSplash(fight, false))
                _splashAt += Tune::kSplashEveryMs;
            else
                _splashAt = now + Tune::kRetryMs;
        }
    }

    void OnBeat(VenoxisFight& fight) override
    {
        Grow(fight);
        // Hethiss keeps his look (a transform aura ending elsewhere restores the native display).
        if (_serene)
            if (Creature* me = fight.Venoxis())
                if (me->GetDisplayId() != kDisplayHethiss)
                    me->SetDisplayId(kDisplayHethiss, kHethissScale);
    }

    void OnEnd(VenoxisFight& fight, bool died) override
    {
        Creature* me = fight.Venoxis();
        if (_blessing)
            CancelBlessingShapes(fight);
        if (me)
        {
            for (auto const& ref : me->GetMap()->GetPlayers())
                if (Player* p = ref.GetSource())
                    p->RemoveAurasDueToSpell(SPELL_BLESSING_MARK);
            if (!died)
            {
                me->RemoveAurasDueToSpell(SPELL_WRATH_OF_HETHISS);
                if (_serene || me->GetDisplayId() == kDisplayHethiss)
                    me->SetDisplayId(me->GetNativeDisplayId());
            }
            if (Creature* spirit = me->GetMap()->GetCreature(_spirit))
                spirit->DespawnOrUnsummon();
        }
        fight.Log("hm-end", Acore::StringFormat("died={} phase={} molt_at={}s splashes={} blessings={} inside={} "
            "cleared={} healed={} burned={} grown={} max_r={:.0f}", died ? 1 : 0, PhaseName(_moltEndsAt != kNever,
            _serene), _moltAtMs / 1000, _splashes, _blessings, _blessingInside, _blessingCleared, _blessingHealed,
            _poolsBurned, _grows, _maxRadius));
    }

    std::string StateLine() const override
    {
        return Acore::StringFormat("serenity phase={} molt_at={}s splashes={} wrath={} ({:.0f}%) nova_every={}s "
            "blessings={} (inside {}, cleared {}, healed {}) burned={} grown={} max_r={:.1f} grow_bonus={}s next "
            "splash {} blessing {}", PhaseName(_moltEndsAt != kNever, _serene), _moltAtMs / 1000, _splashes,
            WrathStacks(_splashes), WrathPct(WrathStacks(_splashes)), _novaEveryMs / 1000, _blessings, _blessingInside,
            _blessingCleared, _blessingHealed, _poolsBurned, _grows, _maxRadius, _growBonusMs / 1000,
            Until(_splashAt, _now), Until(_blessingAt, _now));
    }

    // ---- `.dbtest zg venoxishm <mechanic>` ------------------------------------------------------------------------

    char const* TestMolt(VenoxisFight& fight)
    {
        if (_serene || _moltEndsAt != kNever)
            return "already molted";
        if (fight.CurrentPhase() != ZgVenoxis::Phase::Snake)
            return "he is not the snake yet (`.dbtest zg venoxis snake` first)";
        _moltPending = true;
        StartMolt(fight, "test");
        return nullptr;
    }

    char const* TestSplash(VenoxisFight& fight)
    {
        if (!_serene)
            return "not in Serenity (`molt` first)";
        if (_splashEndsAt != kNever)
            return "a Splash bar is running";
        return StartSplash(fight, true) ? nullptr : "refused (he is casting)";
    }

    char const* TestBlessing(VenoxisFight& fight)
    {
        if (!_serene)
            return "not in Serenity (`molt` first)";
        if (_blessing)
            return "a Blessing is in flight";
        return MarkBlessing(fight, true) ? nullptr : "refused (nobody to bless, or no spirit)";
    }

    // Ages every cloud by `steps` growth steps (the growth clock's test offset, logged).
    void TestGrow(VenoxisFight& fight, uint32 steps)
    {
        _growBonusMs += steps * Tune::kGrowStepMs;
        fight.Log("hm-grow", Acore::StringFormat("test bonus={}s", _growBonusMs / 1000));
        Grow(fight);
    }

private:
    // ---- VX11 the Molt --------------------------------------------------------------------------------------------

    void StartMolt(VenoxisFight& fight, char const* why)
    {
        Creature* me = fight.Venoxis();
        uint32 const now = fight.FightMs();
        me->InterruptNonMeleeSpells(false);
        me->CastSpell(me, SPELL_MOLT, kBarCastFlags);
        fight.HoldKit(now + Tune::kMoltCastMs);
        fight.Say(ZgVenoxis::TEXT_DEATH);
        fight.Say(TEXT_MOLT);
        _moltAtMs = now;
        _moltEndsAt = now + Tune::kMoltCastMs;
        fight.Log("hm-molt", Acore::StringFormat("bar why={} at={}s hp={:.1f}", why, now / 1000, me->GetHealthPct()));
    }

    void EndMolt(VenoxisFight& fight)
    {
        Creature* me = fight.Venoxis();
        uint32 const now = fight.FightMs();
        _serene = true;
        _now = now;
        _lethal.Disarm();                       // the second death is real
        me->RemoveAurasDueToSpell(ZgVenoxis::SPELL_SNAKE_FORM);
        me->SetDisplayId(kDisplayHethiss, kHethissScale);
        me->CastSpell(me, SPELL_MOLT_BURST, true);
        me->SetHealth(std::max<uint32>(1, ReturnHealth(me->GetMaxHealth())));
        SummonSpirit(fight);
        // The acid pools land where he stands: no fixed tank park from now on, BM's drag-out takes him off them.
        fight.SetTankSpot(std::nullopt);
        _tankSpot.reset();
        _novaBaseMs = fight.PoisonNovaEveryMs();
        _novaEveryMs = _novaBaseMs;
        _splashAt = now + Tune::kSplashFirstMs - Tune::kSplashCastMs;
        _blessingAt = now + Tune::kBlessingFirstMs - Tune::kBlessingMarkMs;
        fight.Log("hm-molt", Acore::StringFormat("rise health={} max={} pct={:.0f} spirit={} nova_every={}s "
            "first_splash={}s first_blessing={}s", me->GetHealth(), me->GetMaxHealth(), Tune::kMoltReturnPct,
            _spirit ? 1 : 0, _novaBaseMs / 1000, Tune::kSplashFirstMs / 1000, Tune::kBlessingFirstMs / 1000));
    }

    // The spirit stands with the raid: 6 yd from him toward the shelf's middle (rule 19: on the floor, else at him).
    void SummonSpirit(VenoxisFight& fight)
    {
        Creature* me = fight.Venoxis();
        float const dx = ZgVenoxis::kBestDisc.x - me->GetPositionX();
        float const dy = ZgVenoxis::kBestDisc.y - me->GetPositionY();
        float const len = std::hypot(dx, dy);
        float const angle = len > 1.f ? std::atan2(dy, dx) : me->GetOrientation();
        float const x = me->GetPositionX() + Tune::kSpiritOffsetYd * std::cos(angle);
        float const y = me->GetPositionY() + Tune::kSpiritOffsetYd * std::sin(angle);
        Position spot(me->GetPositionX(), me->GetPositionY(), me->GetPositionZ(), angle);
        float const z = me->GetMapHeight(x, y, me->GetPositionZ() + 4.f);
        if (z > INVALID_HEIGHT && z >= ZgVenoxis::kShelfZMin && z <= ZgVenoxis::kShelfZMax
            && std::fabs(z - me->GetPositionZ()) <= ZgVenoxis::kShelfFloorDz
            && std::hypot(x - ZgVenoxis::kBestDisc.x, y - ZgVenoxis::kBestDisc.y) <= ZgVenoxis::kShelfRadiusYd - 1.f)
            spot.Relocate(x, y, z);
        spot.SetOrientation(std::atan2(me->GetPositionY() - spot.GetPositionY(), me->GetPositionX()
            - spot.GetPositionX()));
        if (Creature* spirit = me->SummonCreature(NPC_SPIRIT, spot, TEMPSUMMON_MANUAL_DESPAWN))
            _spirit = spirit->GetGUID();
    }

    // ---- growth (ruling 57) ---------------------------------------------------------------------------------------

    void Grow(VenoxisFight& fight)
    {
        Creature* me = fight.Venoxis();
        uint32 const now = fight.FightMs();
        _now = now;
        uint32 grew = 0;
        float maxR = 0.f;
        std::vector<CloudView> const clouds = fight.Clouds();
        for (CloudView const& c : clouds)
        {
            if (c.bornMs > now)
                continue;   // its marker is still up
            float const r = GrownRadius(Tune::kCloudBaseRadiusYd, now - c.bornMs + _growBonusMs);
            maxR = std::max(maxR, std::max(r, c.radius));
            if (r <= c.radius + 0.01f)
                continue;
            if (!fight.ResizeCloud(c.id, r))
                continue;
            ++grew;
            if (Creature* stalker = me->GetMap()->GetCreature(c.stalker))
                stalker->SetDisplayId(kDisplayPoolDisc, DiscScale(r));
        }
        // A stalker stood up after its cloud grew (D2 makes the look at the landing) gets the disc too.
        for (CloudView const& c : clouds)
            if (c.radius > Tune::kCloudBaseRadiusYd + 0.01f)
                if (Creature* stalker = me->GetMap()->GetCreature(c.stalker))
                    if (stalker->GetDisplayId() != kDisplayPoolDisc)
                        stalker->SetDisplayId(kDisplayPoolDisc, DiscScale(c.radius));
        _grows += grew;
        _maxRadius = maxR;
        KeepTankSpotClear(fight, now);
        if (grew && now >= _poolLogAt)
        {
            _poolLogAt = now + Tune::kPoolLogEveryMs;
            fight.Log("hm-grow", Acore::StringFormat("grew={} clouds={} max_r={:.0f} total={} hp={:.1f}", grew,
                clouds.size(), maxR, _grows, me->GetHealthPct()));
        }
    }

    // ---- VX12 Acid Splash -----------------------------------------------------------------------------------------

    bool StartSplash(VenoxisFight& fight, bool test)
    {
        Creature* me = fight.Venoxis();
        if (me->HasUnitState(UNIT_STATE_CASTING))
            return false;
        if (me->CastSpell(me, SPELL_ACID_SPLASH_BAR, kBarCastFlags) != SPELL_CAST_OK)
            return false;
        _splashEndsAt = fight.FightMs() + Tune::kSplashCastMs;
        fight.Log("hm-acid-splash", Acore::StringFormat("bar n={} ends_in={}ms{}", _splashes + 1, Tune::kSplashCastMs,
            test ? " test=1" : ""));
        return true;
    }

    void ResolveSplash(VenoxisFight& fight)
    {
        Creature* me = fight.Venoxis();
        _splashEndsAt = kNever;
        ++_splashes;
        uint32 hit = 0;
        for (Player* p : fight.FightPlayers())
        {
            me->CastSpell(p, SPELL_ACID_SPLASH_HIT, true);
            fight.AddVenom(p, int32(Tune::kSplashVenom), "acid-splash");
            ++hit;
        }
        // The pool where he stands (the tank picked the spot), and the pack crawling out of it.
        Position const at = me->GetPosition();
        uint32 const pool = fight.AddCloud(at, Tune::kCloudBaseRadiusYd, true, "acid-splash");
        uint32 const pack = fight.Targets(Tune::kSplashSerpentPerK);
        fight.SummonSerpents(at, pack, "acid-splash");
        // He comes out stronger: one more stack, and Poison Nova sooner.
        uint32 const stacks = DungeonKit::AddStacks(me, SPELL_WRATH_OF_HETHISS, 1, me, Tune::kWrathMaxStacks);
        _novaEveryMs = PoisonNovaEveryAfter(_novaBaseMs, _splashes);
        fight.SetPoisonNovaEveryMs(_novaEveryMs);
        fight.Log("hm-acid-splash", Acore::StringFormat("resolve n={} hit={} pool={} serpents={} wrath={} ({:.0f}%) "
            "nova_every={}s hp={:.1f}", _splashes, hit, pool, pack, stacks, WrathPct(stacks), _novaEveryMs / 1000,
            me->GetHealthPct()));
    }

    // ---- VX13 Blessing of Serenity --------------------------------------------------------------------------------

    bool MarkBlessing(VenoxisFight& fight, bool test)
    {
        if (_blessing)
            return true;    // the last one is still in flight: this beat passes
        Creature* me = fight.Venoxis();
        DungeonKit::PickRule rule;
        rule.nonTank = false;
        rule.maxRange = ZgVenoxis::Tune::kFightRangeYd;
        // The carried circle's drop spot would walk his tank's bot, and him with it (R-PRI-A m3): not his tank.
        if (Unit* victim = me ? me->GetVictim() : nullptr)
            rule.exclude.push_back(victim->GetGUID().GetRawValue());
        Player* target = DungeonKit::PickPlayer(me, rule);
        if (!target)
            return false;
        Creature* spirit = me->GetMap()->GetCreature(_spirit);
        if (spirit && spirit->IsAlive())
        {
            spirit->SetFacingToObject(target);
            spirit->CastSpell(target, SPELL_BLESSING_MARK, true);
        }
        else
            me->AddAura(SPELL_BLESSING_MARK, target);
        fight.Say(TEXT_BLESSING, target);

        Blessing b;
        b.target = target->GetGUID();
        b.landAt = fight.FightMs() + Tune::kBlessingMarkMs;
        Milliseconds const warn(Tune::kBlessingMarkMs);
        // Bots: 4 or more Venom stack on the blessed player; the rest keep out of the circle they carry to a pool's
        // edge (a landing that touches the pools burns them). The tank is in neither (D2's Nova rule: he holds him).
        BossMechanics::Eligibility venomous;
        venomous.roles = BossMechanics::Role::Healer | BossMechanics::Role::Damage;
        venomous.auraSpell = ZgVenoxis::SPELL_VENOM;
        venomous.minStacks = uint8(ZgVenoxis::Tune::kVenomBotStackAt);
        venomous.playersOnly = true;
        MechanicRef stack = Mechanic::Stack(me, target, Tune::kBlessingRadiusYd, warn);
        if (stack.IsValid())
        {
            stack.AnchorOn(target).Eligible(venomous).Within(fight.ShelfBounds())
                .ZTolerance(Tune::kBlessingZToleranceYd).Tag(TAG_BLESSING);
            b.stack = stack.Handle();
            fight.Track(b.stack);
        }
        BossMechanics::Eligibility clean;
        clean.roles = BossMechanics::Role::Healer | BossMechanics::Role::Damage;
        clean.auraSpell = ZgVenoxis::SPELL_VENOM;
        clean.minStacks = 0;
        clean.maxStacks = uint8(ZgVenoxis::Tune::kVenomBotStackAt - 1);
        clean.playersOnly = true;
        BossMechanics::DropSpotRule drop;
        drop.Room(Position(ZgVenoxis::kBestDisc.x, ZgVenoxis::kBestDisc.y, ZgVenoxis::kShelfFloorZ),
            ZgVenoxis::kShelfRadiusYd).Within(fight.ShelfBounds());
        std::vector<CloudView> const clouds = fight.Clouds();
        if (clouds.empty())
            drop.Edge().Away();
        for (CloudView const& c : clouds)
            drop.Prefer(c.at, c.radius + Tune::kBlessingRadiusYd - 1.f);
        MechanicRef out = Mechanic::Circle(me, target, Tune::kBlessingRadiusYd, warn);
        if (out.IsValid())
        {
            out.AnchorOn(target).DropSpot(drop).Eligible(clean).Within(fight.ShelfBounds())
                .ZTolerance(Tune::kBlessingZToleranceYd).Color(BossMechanics::Color::Blue).Tag(TAG_BLESSING_OUT);
            b.out = out.Handle();
            fight.Track(b.out);
        }
        _blessing = b;
        fight.Log("hm-blessing", Acore::StringFormat("mark n={} target={} spirit={} pools={}{} hp={:.1f}",
            _blessings + 1, target->GetName(), spirit ? 1 : 0, clouds.size(), test ? " test=1" : "",
            me->GetHealthPct()));
        return true;
    }

    void LandBlessing(VenoxisFight& fight)
    {
        Creature* me = fight.Venoxis();
        Blessing const b = *_blessing;
        _blessing.reset();
        ++_blessings;
        Player* target = ObjectAccessor::GetPlayer(*me, b.target);
        if (!target || !target->IsInWorld() || target->GetMap() != me->GetMap() || !target->IsAlive())
        {
            fight.Log("hm-blessing", "fizzle target=gone");
            return;
        }
        target->RemoveAurasDueToSpell(SPELL_BLESSING_MARK);
        target->CastSpell(target, SPELL_BLESSING_NOVA, true);
        Position const at = target->GetPosition();
        uint32 inside = 0;
        uint32 cleared = 0;
        for (Player* p : fight.FightPlayers())
        {
            if (p->GetExactDist2d(at.GetPositionX(), at.GetPositionY()) > Tune::kBlessingRadiusYd
                || std::fabs(p->GetPositionZ() - at.GetPositionZ()) > Tune::kBlessingZToleranceYd)
                continue;
            ++inside;
            me->CastSpell(p, SPELL_BLESSING_HIT, true);
            cleared += fight.ClearVenom(p, "blessing");
        }
        // Every pool it touches burns away (no holy ground: VX9 is Holy Fire's; STAGE-D2H question 4).
        std::vector<ZgVenoxis::CloudCircle> circles;
        std::vector<CloudView> const clouds = fight.Clouds();
        circles.reserve(clouds.size());
        for (CloudView const& c : clouds)
            circles.push_back({ c.at.GetPositionX(), c.at.GetPositionY(), c.radius });
        uint32 burned = 0;
        for (std::size_t i : ZgVenoxis::CloudsTouched(at.GetPositionX(), at.GetPositionY(), Tune::kBlessingRadiusYd,
            circles))
            if (fight.RemoveCloud(clouds[i].id, "blessing"))
                ++burned;
        // Ruling 60: the venom flows back to him, up to 10% by the share of the raid inside.
        uint32 const heal = fight.HealByShare(Tune::kBlessingHealPct, inside, "blessing");
        _blessingInside += inside;
        _blessingCleared += cleared;
        _blessingHealed += heal;
        _poolsBurned += burned;
        fight.Log("hm-blessing", Acore::StringFormat("land n={} target={} inside={} held={} cleared={} burned={} "
            "heal={} hp={:.1f}", _blessings, target->GetName(), inside, fight.Held(), cleared, burned, heal,
            me->GetHealthPct()));
    }

    // Before the Molt: once a growing cloud reaches the bot tank's park, the park moves to the nearest clear shelf
    // point (D2's SetTankSpot; ORCH F item: pre-Molt grown clouds over the fixed spot). After the Molt there is none.
    void KeepTankSpotClear(VenoxisFight& fight, uint32 now)
    {
        Creature* me = fight.Venoxis();
        if (!me || !_tankSpot || _serene || _moltEndsAt != kNever || now < _tankSpotCheckAt)
            return;
        std::vector<Disc> discs;
        for (CloudView const& c : fight.Clouds())
            discs.push_back(Disc{ c.at.GetPositionX(), c.at.GetPositionY(), c.radius });
        float const fromX = _tankSpot->GetPositionX();
        float const fromY = _tankSpot->GetPositionY();
        if (!CloudWithin(discs, fromX, fromY, Tune::kTankSpotMoveAtYd))
            return;
        float const nearZ = ZgVenoxis::kShelfFloorZ;
        auto floorZ = [me, nearZ](float x, float y) { return me->GetMapHeight(x, y, nearZ + 4.f); };
        auto onFloor = [&floorZ, nearZ](float x, float y)
        {
            float const z = floorZ(x, y);
            return z > INVALID_HEIGHT && z >= ZgVenoxis::kShelfZMin && z <= ZgVenoxis::kShelfZMax
                && std::fabs(z - nearZ) <= ZgVenoxis::kShelfFloorDz;
        };
        std::optional<Disc> const spot = ClearTankSpot(discs, fromX, fromY, ZgVenoxis::kBestDisc.x,
            ZgVenoxis::kBestDisc.y, ZgVenoxis::kShelfRadiusYd, onFloor);
        if (!spot)
        {
            _tankSpotCheckAt = now + 5000;      // the shelf is covered: the park stays, look again in 5 s
            fight.Log("hm-tank-spot", Acore::StringFormat("stay clouds={} (no clear spot)", discs.size()));
            return;
        }
        _tankSpot = Position(spot->x, spot->y, floorZ(spot->x, spot->y));
        ++_tankSpotMoves;
        fight.SetTankSpot(_tankSpot);
        fight.Log("hm-tank-spot", Acore::StringFormat("move n={} from=({:.1f}, {:.1f}) to=({:.1f}, {:.1f}) clouds={}",
            _tankSpotMoves, fromX, fromY, spot->x, spot->y, discs.size()));
    }

    void CancelBlessingShapes(VenoxisFight& fight)
    {
        Creature* me = fight.Venoxis();
        for (MechanicHandle h : { _blessing->stack, _blessing->out })
            if (h && me)
                Mechanic::Cancel(me, h);
        _blessing.reset();
    }

    DungeonKit::LethalGuard _lethal;
    bool _moltPending = false;
    bool _serene = false;
    uint32 _moltAtMs = 0;
    uint32 _moltEndsAt = kNever;
    uint32 _splashAt = kNever;
    uint32 _splashEndsAt = kNever;
    uint32 _blessingAt = kNever;
    std::optional<Blessing> _blessing;
    uint32 _novaBaseMs = 0;
    uint32 _novaEveryMs = 0;
    ObjectGuid _spirit;
    uint32 _growBonusMs = 0;
    uint32 _poolLogAt = 0;
    std::optional<Position> _tankSpot;      // the bot tank's park before the Molt (D2's best disc, moved off clouds)
    uint32 _tankSpotCheckAt = 0;
    uint32 _tankSpotMoves = 0;
    uint32 _now = 0;
    // counts (the end line, `state`)
    uint32 _splashes = 0;
    uint32 _blessings = 0;
    uint32 _blessingInside = 0;
    uint32 _blessingCleared = 0;
    uint32 _blessingHealed = 0;
    uint32 _poolsBurned = 0;
    uint32 _grows = 0;
    float _maxRadius = 0.f;
};

// ---- `.dbtest zg venoxishm <subcommand>` --------------------------------------------------------------------------

namespace
{
    struct LiveHm
    {
        VenoxisFight* fight = nullptr;
        venoxis_serenity* hm = nullptr;
    };

    // The fighting Venoxis's Serenity, else an error and nothing.
    LiveHm FindLive(ChatHandler* handler)
    {
        LiveHm live;
        Creature* boss = ZgTest::FindBoss(handler, NPC_VENOXIS);
        if (!boss)
            return live;
        live.fight = boss->IsAIEnabled ? dynamic_cast<VenoxisFight*>(boss->AI()) : nullptr;
        if (!live.fight)
        {
            handler->SendErrorMessage("venoxishm: not on boss_venoxis_rework");
            return live;
        }
        live.hm = dynamic_cast<venoxis_serenity*>(live.fight->ActiveHardMode());
        if (!live.hm)
            handler->SendErrorMessage("venoxishm: no hard mode fight (arm the altar or `.dbtest zg hardmode venoxis "
                "on` on heroic, then pull)");
        return live;
    }

    bool Fire(ChatHandler* handler, char const* what, char const* (venoxis_serenity::*fire)(VenoxisFight&))
    {
        LiveHm live = FindLive(handler);
        if (!live.hm)
            return false;
        if (char const* refused = (live.hm->*fire)(*live.fight))
        {
            handler->SendErrorMessage("venoxishm {}: {}", what, refused);
            return false;
        }
        handler->PSendSysMessage("venoxishm {}: fired", what);
        return true;
    }

    bool HandleInfo(ChatHandler* handler)
    {
        InstanceScript* instance = ZgTest::GmInstance(handler);
        if (!instance)
            return false;
        uint32 const boss = kBossSlot;
        handler->PSendSysMessage("{}: boss {}, pull latch {}, kill slot {} {}; aspects in force {}",
            kBossNames[kKillSlot], DungeonTest::StateName(ZulGurubKit::SlotState(instance, boss)),
            instance->GetData(PullArmedData(boss)), kKillSlot,
            DungeonTest::StateName(ZulGurubKit::SlotState(instance, kKillSlot)), ZulGurubKit::AspectCount(instance));
        return true;
    }

    bool HandleState(ChatHandler* handler)
    {
        LiveHm live = FindLive(handler);
        if (!live.hm)
            return false;
        handler->PSendSysMessage("venoxishm: {}", live.hm->StateLine());
        return true;
    }

    bool HandleMolt(ChatHandler* handler) { return Fire(handler, "molt", &venoxis_serenity::TestMolt); }
    bool HandleSplash(ChatHandler* handler) { return Fire(handler, "splash", &venoxis_serenity::TestSplash); }
    bool HandleBlessing(ChatHandler* handler) { return Fire(handler, "blessing", &venoxis_serenity::TestBlessing); }

    // `grow <steps>`: every cloud ages by steps x 10 s (the growth clock's test offset).
    bool HandleGrow(ChatHandler* handler, uint32 steps)
    {
        LiveHm live = FindLive(handler);
        if (!live.hm)
            return false;
        live.hm->TestGrow(*live.fight, std::min<uint32>(steps, 20));
        handler->PSendSysMessage("venoxishm grow: {}", live.hm->StateLine());
        return true;
    }

    ChatCommandTable const& VenoxisHardModeTestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info", HandleInfo, SEC_GAMEMASTER, Console::No },
            { "state", HandleState, SEC_GAMEMASTER, Console::No },
            { "molt", HandleMolt, SEC_GAMEMASTER, Console::No },
            { "splash", HandleSplash, SEC_GAMEMASTER, Console::No },
            { "blessing", HandleBlessing, SEC_GAMEMASTER, Console::No },
            { "grow", HandleGrow, SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_zg_venoxis_hard_mode()
{
    ZgVenoxis::RegisterVenoxisHardMode([](Creature* /*boss*/) { return std::make_unique<venoxis_serenity>(); },
        Tune::kHealthPerPlayer);
    ZgTest::RegisterBoss(kKey, VenoxisHardModeTestCommands());
}
