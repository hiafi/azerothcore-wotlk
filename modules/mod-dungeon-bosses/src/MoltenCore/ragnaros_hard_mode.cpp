/*
 * mod-dungeon-bosses, Molten Core D10H: Ragnaros's hard mode, the seven runes (docs/dungeons/
 * molten-core-ragnaros-rework.md "Hard mode"; HANDOFF 3.7 D10H, 3.11, section 7 #19). Numbers and rules in
 * SevenRunesLogic.h; data in apps/dbc-tools source/npcs/molten_core/ragnaros_hard_mode.py; texts and the flame object
 * in rev_seven_runes_molten_core.sql. The hooks it fills and the fight calls it makes are RagnarosFight.h.
 *
 * The heroic fight with all seven brands held. The blow that would kill him does not: at the next update the stages
 * stop, he has a new bar of 150,000 health per player, and he can die on it. From then on:
 *   Runes         the brand director turns over (BeginTurning): a brand every 20 s from 0:05 in a fixed order. One
 *                 turned on him breaks its rune: +15% damage taken, stacking, its flame goes out and it never fires
 *                 again. The director judges it; Kress waits here for the hammer.
 *   Living Flame  everyone, every 10 s: 15%, then 5% more a pulse.
 *   Smash, Wrath, Hand, Burning Wound and Magma Blast go on: D10's.
 * Bots that carry a brand, or that Blaz's Firesworn walks after, are led to where it turns; a player is told nothing
 * but the brand's own mark.
 *
 * Every firing logs one line "mc ragnaros <mechanic> ..."; the end logs "runes-end" with the counters.
 * `.dbtest mc runes state|rise|flame|break <brand>`; `.dbtest mc fire <brand>` (Brands.cpp) fires one.
 */

#include "BossMechanics.h"
#include "Brands.h"
#include "Chat.h"
#include "ChatCommand.h"
#include "Creature.h"
#include "CreatureAI.h"
#include "DungeonKit.h"
#include "DungeonKitFields.h"
#include "DungeonKitRaid.h"
#include "GameObject.h"
#include "MechanicDescriptor.h"
#include "MoltenCoreKit.h"
#include "MoltenCoreRework.h"
#include "MoltenCoreShared.h"
#include "MoltenCoreTestCommand.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "RagnarosFight.h"
#include "RagnarosLogic.h"
#include "SevenRunesLogic.h"
#include "StringFormat.h"
#include <algorithm>
#include <array>
#include <list>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

using namespace Acore::ChatCommands;

namespace
{
    using namespace McSevenRunes;
    using BossMechanics::MechanicHandle;
    using McRagnaros::RagnarosFight;
    using MoltenCoreKit::BrandTune;
    using MoltenCoreKit::TurnTune;

    constexpr uint8 kSchoolFire = 2;
    constexpr uint32 kLookMs = 3000;
    constexpr float kFireswornSearchYd = 150.f;

    class SevenRunes : public McRagnaros::SevenRunesPackage
    {
    public:
        // ---- the hooks ----------------------------------------------------------------------------------------------

        // Inside the damage hook: noted here, done at the next update.
        bool OnFatalBlow(RagnarosFight& /*fight*/, Unit* /*attacker*/) override { return _gate.Blow(); }

        void OnUpdate(RagnarosFight& fight, uint32 diff) override
        {
            if (_gate.Rising())
            {
                Rise(fight);
                return;
            }
            if (!_gate.Risen())
                return;

            // The director has a fight one update after the pull: asked again until it turned over.
            if (!fight.Brands().Turning())
                TakeBrands(fight);
            for (uint32 const brand : std::exchange(_broken, {}))
                Break(fight, brand);
            for (Fired const& f : std::exchange(_fired, {}))
                Lead(fight, f);
            UpdateLeads(fight, diff);
            if (std::optional<uint32> const pulse = _flame.Step(diff))
                Pulse(fight, *pulse);
        }

        void DescribeExtra(RagnarosFight& /*fight*/, BossMechanics::Descriptor& d) override
        {
            if (_held)
                d.holds.push_back(BossMechanics::HoldEntry::Attacks(MoltenCoreKit::NPC_BRAND_FIRESWORN, 0)
                    .OnUnit(_held.GetRawValue()));
        }

        void OnEnd(RagnarosFight& fight, bool won) override
        {
            Creature* him = fight.Ragnaros();
            for (std::size_t i = 0; i < _flames.size(); ++i)
                RemoveFlame(him, i);
            DropLeads(him, BRAND_NONE);
            him->RemoveAurasDueToSpell(SPELL_BROKEN_RUNE);
            him->RemoveAurasDueToSpell(SPELL_LIVING_FLAME_STATE);
            fight.Log("runes-end", Acore::StringFormat("won={} {}", won ? 1 : 0, Counters()));
        }

        std::string Describe() const override
        {
            uint32 const now = _flame.PhaseMs();
            uint32 const at = _flame.NextAtMs();
            return Acore::StringFormat("runes: {} next pulse {}% in {}ms leads {} firesworn held {} | {}",
                _gate.Risen() ? "risen" : _gate.Rising() ? "rising" : "heroic", LivingFlamePct(_flame.Pulses() + 1),
                _gate.Risen() && at > now ? at - now : 0, _leads.size(), _held ? 1 : 0, Counters());
        }

        // ---- `.dbtest mc runes` -------------------------------------------------------------------------------------

        bool Risen() const { return _gate.Risen(); }
        void TestRise() { _gate.Blow(); }
        void TestFlame() { _flame.Hurry(); }
        void TestBreak(uint32 brand) { _broken.push_back(brand); }

    private:
        struct Fired
        {
            uint32 brand = BRAND_NONE;
            GuidVector picked;
        };

        // A bot's walk with a brand.
        struct LeadSpot
        {
            uint32 brand = BRAND_NONE;
            ObjectGuid bot;
            MechanicHandle spot;
            uint32 endsAt = 0;                      // on the phase's clock
        };

        struct ChainLead
        {
            std::array<ObjectGuid, 2> ends;
            std::array<std::optional<std::size_t>, 2> posts;
            uint32 leftMs = 0;
            uint32 pollMs = 0;
        };

        struct Firesworn
        {
            ObjectGuid unit;
            ObjectGuid goal;                        // whom it was last seen after
            std::optional<std::size_t> post;        // where that one waits for it (a led bot)
            uint32 leftMs = 0;
            uint32 pollMs = 0;
        };

        // ---- the phase ----------------------------------------------------------------------------------------------

        void Rise(RagnarosFight& fight)
        {
            Creature* him = fight.Ragnaros();
            fight.StopStages("rise");
            fight.SetBar(Tune::kBarPerPlayer);
            _gate.Rise();                           // the next fatal blow is one
            him->HandleEmoteCommand(EMOTE_ONESHOT_EMERGE);
            him->AI()->Talk(SAY_RISE);
            him->AI()->Talk(EMOTE_RUNES);
            for (std::size_t i = 0; i < _flames.size(); ++i)
            {
                Vec2 const at = FlameSpot(DungeonKit::PlaneOf(him), i);
                if (GameObject* flame = him->SummonGameObject(GO_RUNE_FLAME, at.x, at.y, Tune::kFlameRingZ, 0.f, 0.f,
                    0.f, 0.f, 0.f, 0))
                    _flames[i] = flame->GetGUID();
            }
            fight.Log("rise", Acore::StringFormat("health={}", him->GetMaxHealth()));
            TakeBrands(fight);
        }

        void TakeBrands(RagnarosFight& fight)
        {
            MoltenCoreKit::TurnSpec spec;
            spec.holds = [&fight](uint32 brand)
            {
                if (brand != BRAND_KRESS)
                    return false;

                std::optional<RagnarosFight::Hammer> const hammer = fight.HammerInFloor();
                return KressHolds(hammer ? std::optional<uint32>(McRagnaros::Tune::kHammerMs - hammer->leftMs)
                    : std::nullopt);
            };
            spec.poolTurns = [&fight](Position const& at)
            {
                std::optional<RagnarosFight::Hammer> const hammer = fight.HammerInFloor();
                return hammer && hammer->at.GetExactDist2d(&at) <= hammer->radius;
            };
            // Both run inside the director's update.
            spec.onTurned = [this](uint32 brand) { _broken.push_back(brand); };
            spec.onFired = [this](uint32 brand, GuidVector const& picked) { _fired.push_back({ brand, picked }); };
            fight.Brands().BeginTurning(fight.Ragnaros(), std::move(spec));
        }

        void Break(RagnarosFight& fight, uint32 brand)
        {
            if (brand >= kBrandCount || (_mask & BrandBit(brand)))
                return;

            _mask |= BrandBit(brand);
            Creature* him = fight.Ragnaros();
            uint32 const runes = MoltenCoreKit::AddTaken(him, SPELL_BROKEN_RUNE, 1, kHardModeKey, kBrandCount);
            auto const place = std::find(MoltenCoreKit::kTurnOrder.begin(), MoltenCoreKit::kTurnOrder.end(), brand);
            std::size_t const i = static_cast<std::size_t>(place - MoltenCoreKit::kTurnOrder.begin());
            if (GameObject* flame = ObjectAccessor::GetGameObject(*him, _flames[i]))
                if (Creature* burst = fight.Summon(MoltenCoreKit::NPC_KIT_STALKER, flame->GetPosition(), kLookMs,
                    false))
                {
                    burst->SetReactState(REACT_PASSIVE);
                    burst->CastSpell(burst, SPELL_RUNE_BURST, true);
                }
            RemoveFlame(him, i);
            DropLeads(him, brand);
            MoltenCoreKit::RaidEmote(him, Acore::StringFormat("The rune of {} breaks.", BrandName(brand)));
            fight.Log("rune-broken", Acore::StringFormat("brand={} runes={} phase={:.1f}", BrandName(brand), runes,
                _flame.PhaseMs() / 1000.f));
        }

        void Pulse(RagnarosFight& fight, uint32 pulse)
        {
            Creature* him = fight.Ragnaros();
            if (pulse == 1)
                him->AI()->Talk(EMOTE_LIVING_FLAME);
            DungeonKit::AddStacks(him, SPELL_LIVING_FLAME_STATE, 1, him, Tune::kFlameStackCap);

            // Everyone, whoever is in the air included. The resolve copies ignore his own modifiers, so Koro's standard
            // goes into the percent.
            GuidSet who;
            for (Player const* p : MoltenCoreKit::LivingPlayers(him, Tune::kRaidYd))
                who.insert(p->GetGUID());
            float const grown = him->HasAura(MoltenCoreKit::SPELL_BRAND_INSPIRE)
                ? 1.f + McRagnaros::Tune::kInspiredPct / 100.f : 1.f;
            DungeonKit::RegistryHitSpec hit;
            hit.pct = float(LivingFlamePct(pulse)) * grown;
            hit.tankPct = hit.pct;
            hit.school = kSchoolFire;
            hit.spellId = SPELL_LIVING_FLAME_HIT;
            hit.weakened = false;
            hit.tag = TAG_LIVING_FLAME;
            DungeonKit::RegistryHit(him, who, hit);
            fight.Log("living-flame", Acore::StringFormat("pulse={} pct={:.0f} players={}{}", pulse, hit.pct,
                who.size(), LivingFlamePct(pulse) >= Tune::kFlameCeilingPct ? " ceiling" : ""));
        }

        void RemoveFlame(Creature* him, std::size_t i)
        {
            if (GameObject* flame = ObjectAccessor::GetGameObject(*him, _flames[i]))
                flame->Delete();
            _flames[i].Clear();
        }

        // ---- the bots -----------------------------------------------------------------------------------------------

        void Lead(RagnarosFight& fight, Fired const& f)
        {
            fight.Log("brand-fired", Acore::StringFormat("brand={} picked={} phase={:.1f}", BrandName(f.brand),
                f.picked.size(), _flame.PhaseMs() / 1000.f));
            switch (f.brand)
            {
                case BRAND_ZETH:
                    LeadAway(fight, f, BrandTune::kZethRadius, BrandTune::kZethFuseMs, TAG_LEAD_BOMB);
                    break;
                case BRAND_MAZJ:
                    LeadAway(fight, f, BrandTune::kMazjRadius, BrandTune::kMazjMarkMs, TAG_LEAD_PORTAL);
                    break;
                case BRAND_THERI:
                    if (f.picked.size() == 2)
                    {
                        _chain = ChainLead{ { f.picked[0], f.picked[1] }, {}, BrandTune::kTheriLifeMs, 0 };
                        LeadChain(fight);
                    }
                    break;
                case BRAND_KRESS:
                    LeadPools(fight, f);
                    break;
                case BRAND_BLAZ:
                    LeadFiresworn(fight, f);
                    break;
                default:
                    // Koro: the standard's own job sends a bot whose target he is. Mohn: a pulse burns one stack, and
                    // nobody is sent into a pool for the other this late (see the stage report).
                    break;
            }
        }

        void Send(Creature* him, uint32 brand, Player const* bot, Position const& at, uint32 ms, uint32 tag,
            float radius = Tune::kPostYd)
        {
            // One walk a bot: the newer brand's.
            DropLeadSpots(him, [bot](LeadSpot const& l) { return l.bot == bot->GetGUID(); });
            std::unordered_map<ObjectGuid, Position> spot;
            spot.emplace(bot->GetGUID(), at);
            MechanicHandle const h = Mechanic::Spot(him, spot, Milliseconds(ms), radius).NoTelegraph()
                .Within(MoltenCoreKit::FloorBounds(kSlot)).Tag(tag).Handle();
            if (!h)
                return;

            ++_led;
            _leads.push_back({ brand, bot->GetGUID(), h, _flame.PhaseMs() + ms });
        }

        static Position PostAt(std::size_t i)
        {
            return Position(kPosts[i].x, kPosts[i].y, kPosts[i].z, 0.f);
        }

        // A bomb or a portal: one bot of those picked, the one with the emptiest post and the shortest walk.
        void LeadAway(RagnarosFight& fight, Fired const& f, float radius, uint32 ms, uint32 tag)
        {
            Creature* him = fight.Ragnaros();
            Vec2 const center = DungeonKit::PlaneOf(him);
            Player* sent = nullptr;
            std::size_t post = 0;
            float walk = 0.f;
            for (ObjectGuid const& guid : f.picked)
            {
                Player* p = ObjectAccessor::GetPlayer(*him, guid);
                if (!p || !p->IsAlive() || !MoltenCoreKit::IsBotPlayer(p))
                    continue;

                std::vector<Vec2> others;
                for (Player const* o : fight.FightPlayers())
                    if (o != p)
                        others.push_back(DungeonKit::PlaneOf(o));
                Vec2 const from = DungeonKit::PlaneOf(p);
                std::optional<std::size_t> const at = PickPost(center, from, others, radius + Tune::kCrowdSlackYd,
                    ReachYd(ms));
                if (!at)
                    continue;

                float const yards = WalkYd(center, from, kPosts[*at].XY());
                if (!sent || yards < walk)
                {
                    sent = p;
                    post = *at;
                    walk = yards;
                }
            }
            if (sent)
                Send(him, f.brand, sent, PostAt(post), ms, tag);
            else
                ++_unled;
        }

        void LeadPools(RagnarosFight& fight, Fired const& f)
        {
            Creature* him = fight.Ragnaros();
            std::optional<RagnarosFight::Hammer> const hammer = fight.HammerInFloor();
            if (!hammer)
                return;

            Vec2 const center = DungeonKit::PlaneOf(him);
            Vec2 const at{ hammer->at.GetPositionX(), hammer->at.GetPositionY() };
            std::vector<std::pair<float, Player*>> near;
            for (ObjectGuid const& guid : f.picked)
            {
                Player* p = ObjectAccessor::GetPlayer(*him, guid);
                if (!p || !p->IsAlive() || !MoltenCoreKit::IsBotPlayer(p))
                    continue;

                float const yards = p->GetExactDist2d(&hammer->at);
                if (yards <= ReachYd(BrandTune::kKressMarkMs))
                    near.emplace_back(yards, p);
            }
            std::sort(near.begin(), near.end(), [](auto const& a, auto const& b) { return a.first < b.first; });

            uint32 sent = 0;
            for (uint32 side = 0; side < Tune::kPoolBots && sent < near.size(); ++side)
            {
                Vec2 const spot = HammerSpot(center, at, side);
                Position const dry = MoltenCoreKit::DrySpot(him, Position(spot.x, spot.y, hammer->at.GetPositionZ(),
                    0.f));
                if (hammer->at.GetExactDist2d(&dry) <= Tune::kHammerInsideYd)
                    Send(him, BRAND_KRESS, near[sent++].second, dry, BrandTune::kKressMarkMs, TAG_LEAD_POOL);
            }
            if (!sent)
                ++_unled;
        }

        // Theri: two bots take opposite posts; a bot chained to a player keeps across him from wherever the player is.
        void LeadChain(RagnarosFight& fight)
        {
            Creature* him = fight.Ragnaros();
            std::array<Player*, 2> ends{};
            std::array<bool, 2> bot{};
            for (std::size_t i = 0; i < 2; ++i)
            {
                ends[i] = ObjectAccessor::GetPlayer(*him, _chain->ends[i]);
                if (!ends[i] || !ends[i]->IsAlive())
                    return;

                bot[i] = MoltenCoreKit::IsBotPlayer(ends[i]);
            }

            Vec2 const center = DungeonKit::PlaneOf(him);
            uint32 const across = TurnTune::kChainMs;
            float const reach = ReachYd(_chain->leftMs > across ? _chain->leftMs - across : 0);
            std::array<std::optional<std::size_t>, 2> posts = _chain->posts;
            if (bot[0] && bot[1])
            {
                if (posts[0])
                    return;

                std::optional<Vec2> tank;
                if (Unit const* victim = him->GetVictim())
                    tank = DungeonKit::PlaneOf(victim);
                if (auto const pair = PickChainPosts(center, DungeonKit::PlaneOf(ends[0]), DungeonKit::PlaneOf(ends[1]),
                    tank, reach))
                    posts = { pair->first, pair->second };
            }
            else if (bot[0] || bot[1])
            {
                std::size_t const led = bot[0] ? 0 : 1;
                Vec2 const other = DungeonKit::PlaneOf(ends[1 - led]);
                if (posts[led] && AcrossHim(center, kPosts[*posts[led]].XY(), other))
                    return;

                if (auto const post = PickAcrossPost(center, DungeonKit::PlaneOf(ends[led]), other, reach))
                    posts[led] = post;
            }
            if (posts == _chain->posts)
                return;

            DropLeadSpots(him, [](LeadSpot const& l) { return l.brand == BRAND_THERI; });
            _chain->posts = posts;
            for (std::size_t i = 0; i < 2; ++i)
                if (posts[i])
                    Send(him, BRAND_THERI, ends[i], PostAt(*posts[i]), _chain->leftMs, TAG_LEAD_CHAIN);
        }

        // Blaz: the Firesworn walks after its goal, so a marked bot goes to a post near him and waits there. A player
        // is never moved. The other bots leave the Firesworn alone until it is near him.
        void LeadFiresworn(RagnarosFight& fight, Fired const& f)
        {
            Creature* him = fight.Ragnaros();
            DropLeads(him, BRAND_BLAZ);
            std::list<Creature*> found;
            him->GetCreatureListWithEntryInGrid(found, MoltenCoreKit::NPC_BRAND_FIRESWORN, kFireswornSearchYd);
            for (Creature const* unit : found)
            {
                MoltenCoreKit::FireswornMarch const* march = MoltenCoreKit::FireswornMarch::Of(unit);
                if (!march || march->Step() != MoltenCoreKit::MarchStep::Marching || f.picked.empty()
                    || march->Goal() != f.picked.front())
                    continue;

                _firesworn = Firesworn{};
                _firesworn->unit = unit->GetGUID();
                _firesworn->leftMs = Tune::kFireswornHoldMs;
                UpdateFiresworn(fight);
                return;
            }
            ++_unled;
        }

        void UpdateFiresworn(RagnarosFight& fight)
        {
            Creature* him = fight.Ragnaros();
            Creature const* unit = ObjectAccessor::GetCreature(*him, _firesworn->unit);
            MoltenCoreKit::FireswornMarch const* march = MoltenCoreKit::FireswornMarch::Of(unit);
            if (!march || march->Step() != MoltenCoreKit::MarchStep::Marching)
            {
                // Touched, killed or gone: its bot walks out of the burst like everyone else.
                DropLeads(him, BRAND_BLAZ);
                Hold(fight, ObjectGuid::Empty);
                return;
            }

            Player const* goal = ObjectAccessor::GetPlayer(*him, march->Goal());
            if (!goal || !goal->IsAlive())
            {
                Hold(fight, ObjectGuid::Empty);
                return;                             // the march picks its next goal
            }

            Vec2 const center = DungeonKit::PlaneOf(him);
            Vec2 const at = DungeonKit::PlaneOf(unit);
            if (_firesworn->goal != goal->GetGUID())
            {
                DropLeadSpots(him, [](LeadSpot const& l) { return l.brand == BRAND_BLAZ; });
                _firesworn->goal = goal->GetGUID();
                _firesworn->post.reset();
                if (MoltenCoreKit::IsBotPlayer(goal))
                {
                    std::vector<Vec2> others;
                    for (Player const* o : fight.FightPlayers())
                        if (o != goal)
                            others.push_back(DungeonKit::PlaneOf(o));
                    _firesworn->post = PickFireswornPost(center, DungeonKit::PlaneOf(goal), at, others,
                        TurnTune::kNearYd);
                }
                if (_firesworn->post)
                    Send(him, BRAND_BLAZ, goal, PostAt(*_firesworn->post), _firesworn->leftMs, TAG_LEAD_FIRESWORN,
                        Tune::kFireswornPostYd);
                else
                    ++_unled;
            }
            Vec2 const to = _firesworn->post ? kPosts[*_firesworn->post].XY() : DungeonKit::PlaneOf(goal);
            Hold(fight, HoldFiresworn(center, at, to, TurnTune::kNearYd) ? _firesworn->unit : ObjectGuid::Empty);
        }

        void Hold(RagnarosFight& fight, ObjectGuid unit)
        {
            if (unit == _held)
                return;

            _held = unit;
            fight.RefreshDescriptor();
            fight.Log("firesworn-hold", Acore::StringFormat("on={}", unit ? 1 : 0));
        }

        void UpdateLeads(RagnarosFight& fight, uint32 diff)
        {
            uint32 const now = _flame.PhaseMs();
            std::erase_if(_leads, [now](LeadSpot const& l) { return now >= l.endsAt; });
            if (_chain)
            {
                _chain->leftMs = _chain->leftMs > diff ? _chain->leftMs - diff : 0;
                _chain->pollMs += diff;
                if (!_chain->leftMs)
                {
                    if (!_chain->posts[0] && !_chain->posts[1])
                        ++_unled;
                    _chain.reset();
                }
                else if (_chain->pollMs >= Tune::kChainPollMs)
                {
                    _chain->pollMs = 0;
                    LeadChain(fight);
                }
            }
            if (_firesworn)
            {
                _firesworn->leftMs = _firesworn->leftMs > diff ? _firesworn->leftMs - diff : 0;
                _firesworn->pollMs += diff;
                if (!_firesworn->leftMs)
                    DropLeads(fight.Ragnaros(), BRAND_BLAZ);
                else if (_firesworn->pollMs >= Tune::kFireswornPollMs)
                {
                    _firesworn->pollMs = 0;
                    UpdateFiresworn(fight);
                }
            }
            else
                Hold(fight, ObjectGuid::Empty);     // it is over: a turn, the time limit or its burst
        }

        template <class Which>
        void DropLeadSpots(Creature* him, Which const& which)
        {
            std::erase_if(_leads, [him, &which](LeadSpot const& l)
            {
                if (!which(l))
                    return false;

                Mechanic::Cancel(him, l.spot);
                return true;
            });
        }

        // `brand` is over (BRAND_NONE: all of them).
        void DropLeads(Creature* him, uint32 brand)
        {
            DropLeadSpots(him, [brand](LeadSpot const& l) { return brand == BRAND_NONE || l.brand == brand; });
            if (brand == BRAND_NONE || brand == BRAND_THERI)
                _chain.reset();
            if (brand == BRAND_NONE || brand == BRAND_BLAZ)
                _firesworn.reset();
        }

        std::string Counters() const
        {
            return Acore::StringFormat("risen={} phase={:.1f} pulses={} runes={} broken={:#04x} led={} unled={}",
                _gate.Risen() ? 1 : 0, _flame.PhaseMs() / 1000.f, _flame.Pulses(), BrandCount(_mask), _mask, _led,
                _unled);
        }

        PhaseGate _gate;
        LivingFlame _flame;
        uint32 _mask = 0;                                   // the broken runes, by brand
        std::array<ObjectGuid, kBrandCount> _flames;        // by the turning order
        std::vector<uint32> _broken;                        // turned since the last update
        std::vector<Fired> _fired;
        std::vector<LeadSpot> _leads;
        std::optional<ChainLead> _chain;
        std::optional<Firesworn> _firesworn;
        ObjectGuid _held;                                   // the Firesworn the bots leave alone
        uint32 _led = 0;
        uint32 _unled = 0;
    };

    // ---- `.dbtest mc runes` -----------------------------------------------------------------------------------------

    SevenRunes* FindPackage(ChatHandler* handler)
    {
        if (!McTest::RequireMoltenCore(handler))
            return nullptr;

        RagnarosFight* fight = McRagnaros::FindRagnarosFight(handler->GetPlayer()->GetMap());
        SevenRunes* package = fight ? dynamic_cast<SevenRunes*>(fight->Package()) : nullptr;
        if (!package)
            handler->SendErrorMessage("Ragnaros is not in a hard mode fight (`.dbtest mc ragnaros hardmode`, then "
                "pull him).");
        return package;
    }

    SevenRunes* FindRisen(ChatHandler* handler)
    {
        SevenRunes* package = FindPackage(handler);
        if (package && !package->Risen())
        {
            handler->SendErrorMessage("He has not risen yet (`.dbtest mc runes rise`).");
            return nullptr;
        }
        return package;
    }

    bool HandleState(ChatHandler* handler)
    {
        SevenRunes const* package = FindPackage(handler);
        if (!package)
            return false;

        handler->SendSysMessage(package->Describe());
        return true;
    }

    // As the fatal blow would: he rises at the next update.
    bool HandleRise(ChatHandler* handler)
    {
        SevenRunes* package = FindPackage(handler);
        if (!package)
            return false;

        package->TestRise();
        return true;
    }

    bool HandleFlame(ChatHandler* handler)
    {
        SevenRunes* package = FindRisen(handler);
        if (!package)
            return false;

        package->TestFlame();
        return true;
    }

    // The rune only: its brand still fires, since nothing turned it.
    bool HandleBreak(ChatHandler* handler, std::string const& name)
    {
        SevenRunes* package = FindRisen(handler);
        if (!package)
            return false;

        uint32 const brand = BrandOfKey(name);
        if (brand >= kBrandCount)
        {
            handler->SendErrorMessage("Unknown brand: kress, mohn, blaz, mazj, zeth, koro or theri.");
            return false;
        }
        package->TestBreak(brand);
        return true;
    }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "", McTest::BossRun<kSlot>, SEC_GAMEMASTER, Console::No },
            { "state", HandleState, SEC_GAMEMASTER, Console::No },
            { "rise", HandleRise, SEC_GAMEMASTER, Console::No },
            { "flame", HandleFlame, SEC_GAMEMASTER, Console::No },
            { "break", HandleBreak, SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_ragnaros_hard_mode_rework()
{
    McRagnaros::RegisterSevenRunes([](McRagnaros::RagnarosFight& /*fight*/) { return std::make_unique<SevenRunes>(); });
    McTest::RegisterBoss(kHardModeKey, TestCommands());
}
