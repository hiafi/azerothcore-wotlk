/*
 * mod-dungeon-bosses, Uldaman: the Makers' Lights (MakersLights.h), WP-D3's implementation of WP-S0's contract
 * (handoff section 3.2 item 7, s7 #8 A, #26 (f) A, #27 A; SP IR1, IR2, HM1, HM3; rules 2, 11, 15, 17, 22, 25, 27, 39,
 * 43; RB-1, RB-35, RB-36). Ironaya calls it first (boss_ironaya_rework.cpp); D9H calls it with Archaedas as the owner.
 * The numbers come only through the spec structs; the pure rules are MakersLightsLogic.h.
 *
 *   InfusionFrame   the two Infusion auras put on by the owner (AddAura: no range, no LoS), the 2 / 3 split by
 *                   AssignColors with the tank (the role provider's: the owner's victim) and the healer apart; the
 *                   reshuffle emote; a Brand's flip (until the next reshuffle, s7 #26 f A); a 1 s beat that puts a
 *                   missing aura back on an assigned living player (a battle rez), gives a late joiner the color with
 *                   fewer players and refreshes every aura's life (MakersLightsLogic.h kInfusionAuraMs).
 *   MakersHammer    Cast(color, target): the owner's bar (one bar for a pair cast in the same beat), the emote naming
 *                   the color, at the target's spot: the colored disc (rune stalker 301221), a registry Soak for its
 *                   color (count = every living player of it) and a Zone for everyone else (lacks the color: the
 *                   resolve copy, the other color's percent on the tank row too, Weakened), both resolved at the bar's
 *                   end. The Soak's OnResolve only queues its hits (rule 11, RB-35: a weak sink, nothing else
 *                   captured); Update deals the split (or the unsoaked group hit) on the owner's next tick. A hammer
 *                   the registry refused or never answered is resolved by the same geometry 1 s later (rule 15).
 *
 * Every firing logs "uldaman-build <bossKey> <mechanic> ...". No stock code is mirrored.
 */

#include "MakersLights.h"
#include "BossMechanics.h"
#include "Creature.h"
#include "CreatureAI.h"
#include "DungeonKit.h"
#include "Map.h"
#include "MechanicProviders.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "SpellAuras.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include "UldamanKit.h"
#include <algorithm>
#include <cmath>
#include <unordered_map>
#include <unordered_set>

namespace MakersLights
{
    namespace
    {
        using BossMechanics::MechanicHandle;
        using BossMechanics::MechanicRef;

        Milliseconds Ms(uint32 ms)
        {
            return Milliseconds(ms);
        }

        void LogMl(char const* bossKey, char const* mechanic, std::string const& detail = {})
        {
            DungeonKit::LogMechanic(UldamanRework::kLogDungeon, bossKey, mechanic, detail);
        }

        BossMechanics::Color MarkerColor(Color c)
        {
            switch (MarkerOf(c))
            {
                case Marker::White:
                    return BossMechanics::Color::White;
                case Marker::Purple:
                    return BossMechanics::Color::Purple;
                case Marker::Yellow:
                default:
                    return BossMechanics::Color::Yellow;
            }
        }

        bool Counts(Player const* p)
        {
            return p && p->IsInWorld() && p->IsAlive() && !p->IsGameMaster();
        }

        // The players of the owner's fight: alive, not GMs, in combat with it, on its floor (rule 39).
        std::vector<Player*> FightPlayersOf(Creature* owner)
        {
            std::vector<Player*> out;
            if (!owner || !owner->IsInWorld())
                return out;
            for (auto const& ref : owner->GetMap()->GetPlayers())
            {
                Player* p = ref.GetSource();
                if (Counts(p) && owner->IsInCombatWith(p) && UldamanRework::SameFloor(owner, p))
                    out.push_back(p);
            }
            return out;
        }

        // One color read (rule 43, RB-36): the Infusion aura the unit carries.
        Color AuraColor(Unit const* unit)
        {
            if (!unit)
                return Color::None;
            if (unit->HasAura(SPELL_INFUSION_HOLY))
                return Color::Holy;
            if (unit->HasAura(SPELL_INFUSION_ARCANE))
                return Color::Arcane;
            return Color::None;
        }
    }

    // ================================================================================================================
    // InfusionFrame
    // ================================================================================================================
    namespace
    {
        class InfusionFrameImpl final : public InfusionFrame
        {
        public:
            InfusionFrameImpl(Creature* owner, InfusionSpec const& spec)
                : _owner(owner), _map(owner ? owner->GetMap() : nullptr),
                _ownerGuid(owner ? owner->GetGUID() : ObjectGuid::Empty), _spec(spec)
            {
            }

            void Assign(std::vector<Player*> const& players) override
            {
                Split(players, "infusion-assign");
            }

            void Reshuffle(std::vector<Player*> const& players) override
            {
                if (_spec.reshuffleText && OwnerLive())
                    _owner->AI()->Talk(*_spec.reshuffleText);
                ++_reshuffles;
                Split(players, "infusion-reshuffle");
            }

            void Flip(Player* player) override
            {
                if (!_active || !Counts(player))
                    return;
                auto it = _assigned.find(player->GetGUID());
                if (it == _assigned.end())
                    return;
                Color const from = AuraColor(player) != Color::None ? AuraColor(player) : it->second;
                Color const to = Other(from);
                Apply(player, to);
                it->second = to;
                _flipped.insert(player->GetGUID());
                ++_flips;
                LogMl(_spec.bossKey, "infusion-flip", Acore::StringFormat("player={} {}->{}", player->GetName(),
                    ColorName(from), ColorName(to)));
            }

            Color ColorOf(Unit const* unit) const override
            {
                return AuraColor(unit);
            }

            std::vector<Player*> PlayersOf(Color color) override
            {
                std::vector<Player*> out;
                if (color == Color::None)
                    return out;
                if (!_owner || !_owner->IsInWorld())
                    return out;
                for (auto const& [guid, assigned] : _assigned)
                {
                    Player* p = PlayerOnMap(guid);
                    if (Counts(p) && AuraColor(p) == color && _owner->IsInCombatWith(p)
                        && UldamanRework::SameFloor(_owner, p))
                        out.push_back(p);
                }
                return out;
            }

            void Update(uint32 diff) override
            {
                if (!_active || !OwnerLive())
                    return;
                _beatMs += diff;
                if (_beatMs < kInfusionReassertMs)
                    return;
                _beatMs = 0;

                // Rule 25: an assigned living player missing their aura gets it back; every aura's life is refreshed.
                for (auto const& [guid, color] : _assigned)
                {
                    Player* p = PlayerOnMap(guid);
                    if (!Counts(p))
                        continue;
                    if (AuraColor(p) != color || !p->HasAura(AuraOf(color), _ownerGuid))
                    {
                        Apply(p, color);    // also replaces an orphan of a former owner (a logout, a restart)
                        LogMl(_spec.bossKey, "infusion-reassert", Acore::StringFormat("player={} color={}",
                            p->GetName(), ColorName(color)));
                    }
                    else if (Aura* aura = p->GetAura(AuraOf(color), _ownerGuid))
                        aura->RefreshDuration();
                }

                // A fight player the split never saw: the color with fewer players now.
                for (Player* p : FightPlayersOf(_owner))
                {
                    if (_assigned.count(p->GetGUID()))
                        continue;
                    uint32 holy = 0;
                    uint32 arcane = 0;
                    for (auto const& [guid, color] : _assigned)
                        ++(color == Color::Holy ? holy : arcane);
                    Color const color = ColorForJoiner(holy, arcane, urand(0, 1) == 0);
                    _assigned[p->GetGUID()] = color;
                    Apply(p, color);
                    LogMl(_spec.bossKey, "infusion-joiner", Acore::StringFormat("player={} color={} holy={} arcane={}",
                        p->GetName(), ColorName(color), holy, arcane));
                }
            }

            void Clear() override
            {
                for (auto const& [guid, color] : _assigned)
                    if (Player* p = PlayerOnMap(guid))
                        RemoveBoth(p);
                // Anyone else still wearing one of ours (a player who left the fight on the map).
                if (_map)
                    for (auto const& ref : _map->GetPlayers())
                        if (Player* p = ref.GetSource())
                            RemoveBoth(p);
                _assigned.clear();
                _flipped.clear();
                _active = false;
                _beatMs = 0;
            }

            std::string Describe() const override
            {
                uint32 holy = 0;
                uint32 arcane = 0;
                for (auto const& [guid, color] : _assigned)
                    ++(color == Color::Holy ? holy : arcane);
                return Acore::StringFormat("infusion active={} holy={} arcane={} flipped={} reshuffles={} flips={}",
                    _active ? 1 : 0, holy, arcane, _flipped.size(), _reshuffles, _flips);
            }

        private:
            bool OwnerLive() const
            {
                return _owner && _owner->IsInWorld() && _owner->IsAlive();
            }

            Player* PlayerOnMap(ObjectGuid guid) const
            {
                Player* p = _map ? ObjectAccessor::GetPlayer(_map, guid) : nullptr;
                return p && p->IsInWorld() ? p : nullptr;
            }

            void RemoveBoth(Player* p)
            {
                p->RemoveAurasDueToSpell(SPELL_INFUSION_HOLY, _ownerGuid);
                p->RemoveAurasDueToSpell(SPELL_INFUSION_ARCANE, _ownerGuid);
            }

            void Apply(Player* p, Color color)
            {
                p->RemoveAurasDueToSpell(AuraOf(Other(color)));
                if (!OwnerLive() || color == Color::None)
                    return;
                if (p->HasAura(AuraOf(color), _ownerGuid))
                    return;
                p->RemoveAurasDueToSpell(AuraOf(color));    // an orphan from another caster (saved over a logout)
                _owner->AddAura(AuraOf(color), p);
            }

            void Split(std::vector<Player*> const& players, char const* mechanic)
            {
                for (auto const& [guid, color] : _assigned)
                    if (Player* p = PlayerOnMap(guid))
                        RemoveBoth(p);
                _assigned.clear();
                _flipped.clear();
                if (!OwnerLive())
                    return;

                std::vector<Player*> pool;
                std::vector<Member> members;
                BossMechanics::RoleProvider const& roles = BossMechanics::GetRoleProvider();
                for (Player* p : players)
                {
                    if (!Counts(p) || std::find(pool.begin(), pool.end(), p) != pool.end())
                        continue;
                    BossMechanics::Role const role = roles.Get(_owner, p);
                    pool.push_back(p);
                    members.push_back({ p->GetGUID().GetRawValue(), BossMechanics::HasRole(role,
                        BossMechanics::Role::Tank), BossMechanics::HasRole(role, BossMechanics::Role::Healer) });
                }
                std::vector<Color> const colors = AssignColors(members, urand(1, 0x7FFFFFFF));
                std::string detail;
                for (std::size_t i = 0; i < pool.size(); ++i)
                {
                    _assigned[pool[i]->GetGUID()] = colors[i];
                    Apply(pool[i], colors[i]);
                    detail += Acore::StringFormat(" {}:{}{}{}", pool[i]->GetName(), ColorName(colors[i]),
                        members[i].tank ? "(tank)" : "", members[i].healer ? "(healer)" : "");
                }
                _active = true;
                _beatMs = 0;
                ++_assigns;
                LogMl(_spec.bossKey, mechanic, Acore::StringFormat("players={}{}", pool.size(), detail));
            }

            Creature* _owner;
            Map* _map;
            ObjectGuid _ownerGuid;
            InfusionSpec _spec;
            std::unordered_map<ObjectGuid, Color> _assigned;
            std::unordered_set<ObjectGuid> _flipped;
            bool _active = false;
            uint32 _beatMs = 0;
            uint32 _assigns = 0;
            uint32 _reshuffles = 0;
            uint32 _flips = 0;
        };
    }

    std::unique_ptr<InfusionFrame> MakeInfusionFrame(Creature* owner, InfusionSpec const& spec)
    {
        return std::make_unique<InfusionFrameImpl>(owner, spec);
    }

    // ================================================================================================================
    // MakersHammer
    // ================================================================================================================
    namespace
    {
        // The Soak's resolve results, queued for the owner's tick (rule 11; RB-35: the registry may outlive the hammer,
        // so its callback holds only a weak pointer to this).
        struct HammerSink
        {
            struct Result
            {
                uint32 mechanicId = 0;
                std::vector<ObjectGuid> hits;
            };
            std::vector<Result> results;
        };

        class MakersHammerImpl final : public MakersHammer
        {
        public:
            MakersHammerImpl(Creature* owner, InfusionFrame& colors, HammerSpec const& spec)
                : _owner(owner), _map(owner ? owner->GetMap() : nullptr), _colors(colors), _spec(spec),
                _tags(HammerTagsOf(owner ? owner->GetEntry() : 0, spec.soakTag, spec.zoneTag)),
                _sink(std::make_shared<HammerSink>())
            {
            }

            bool Cast(Color color, Unit* target) override
            {
                if (color == Color::None || !target || !target->IsInWorld() || !OwnerLive())
                    return Refuse(color, "no-target");
                for (Flight const& f : _flights)
                    if (f.color == color)
                        return Refuse(color, "in-flight");

                // The bar: one per beat (a pair rides on the first's bar). Over another cast of the owner it is
                // refused, or falls with no bar of its own when the spec says so (HammerBarFor; ruling 33).
                bool ridesBar = false;
                for (Flight const& f : _flights)
                    if (f.ageMs <= kHammerSharedBarMs)
                        ridesBar = true;
                HammerBar const bar = HammerBarFor(_spec.castSpell != 0, ridesBar,
                    _owner->HasUnitState(UNIT_STATE_CASTING), _spec.fallOverOwnerCast);
                if (bar == HammerBar::Refuse)
                    return Refuse(color, "owner-casting");
                if (bar == HammerBar::Own)
                {
                    SpellCastResult const result = _owner->CastSpell(_owner, _spec.castSpell, false);
                    if (result != SPELL_CAST_OK)
                        return Refuse(color, Acore::StringFormat("bar-result-{}", uint32(result)).c_str());
                }
                std::optional<uint8> const text = color == Color::Holy ? _spec.holyText : _spec.arcaneText;
                if (text)
                    _owner->AI()->Talk(*text);

                Flight f;
                f.color = color;
                f.target = target->GetGUID();
                f.at = Position(target->GetPositionX(), target->GetPositionY(), target->GetPositionZ(), 0.f);
                std::size_t const ofColor = _colors.PlayersOf(color).size();
                Register(f, SoakCountFor(ofColor));
                f.disc = SpawnDisc(color, f.at);
                _flights.push_back(f);
                ++_casts;
                LogMl(_spec.bossKey, "hammer", Acore::StringFormat("color={} target={} at=({:.1f}, {:.1f}) count={} "
                    "bar={} soak={} zone={}", ColorName(color), target->GetName(), f.at.GetPositionX(),
                    f.at.GetPositionY(), uint32(SoakCountFor(ofColor)),
                    bar == HammerBar::Own ? "own" : ridesBar ? "shared" : "none", f.soak.id, f.zone.id));
                return true;
            }

            bool Casting() const override
            {
                return !_flights.empty();
            }

            void Update(uint32 diff) override
            {
                if (_flights.empty())
                {
                    _sink->results.clear();
                    return;
                }
                // The registry's answers first (queued by the Soak's OnResolve).
                std::vector<HammerSink::Result> results;
                results.swap(_sink->results);
                for (HammerSink::Result const& r : results)
                    for (Flight& f : _flights)
                        if (!f.done && f.soak.id == r.mechanicId)
                            Resolve(f, &r.hits, "registry");

                for (Flight& f : _flights)
                {
                    if (f.done)
                        continue;
                    f.ageMs += diff;
                    if (!f.fallShown && f.ageMs + kHammerFallLeadMs >= _spec.castMs)
                    {
                        f.fallShown = true;
                        if (Creature* disc = DiscOf(f))
                            disc->CastSpell(disc, SPELL_HAMMER_FALL_LOOK, true);
                    }
                    if (f.ageMs >= _spec.castMs + kHammerResolveGraceMs)
                        Resolve(f, nullptr, "script");     // rule 15: the registry refused or never answered
                }
                _flights.erase(std::remove_if(_flights.begin(), _flights.end(), [](Flight const& f) { return f.done; }),
                    _flights.end());
            }

            void Clear() override
            {
                for (Flight& f : _flights)
                    Drop(f);
                _flights.clear();
                _sink->results.clear();
            }

            std::string Describe() const override
            {
                std::string inFlight;
                for (Flight const& f : _flights)
                    inFlight += Acore::StringFormat(" {}@{}ms", ColorName(f.color), f.ageMs);
                return Acore::StringFormat("hammer casts={} resolved={} unsoaked={} refused={} in-flight={}{}", _casts,
                    _resolved, _unsoaked, _refused, _flights.size(), inFlight);
            }

        private:
            struct Flight
            {
                Color color = Color::None;
                ObjectGuid target;
                Position at;
                MechanicHandle soak;
                MechanicHandle zone;
                ObjectGuid disc;
                uint32 ageMs = 0;
                bool fallShown = false;
                bool done = false;
            };

            bool OwnerLive() const
            {
                return _owner && _owner->IsInWorld() && _owner->IsAlive();
            }

            bool Refuse(Color color, char const* why)
            {
                ++_refused;
                LogMl(_spec.bossKey, "hammer-refused", Acore::StringFormat("color={} why={}", ColorName(color), why));
                return false;
            }

            // The Soak for its color and the Zone for everyone else, at the bar's start, resolved at its end (rule 43:
            // both read the Infusion aura; rule 39: the 2D circles keep to the spot's floor).
            void Register(Flight& f, uint8 count)
            {
                std::weak_ptr<HammerSink> weak = _sink;
                BossMechanics::Eligibility own;
                own.auraSpell = AuraOf(f.color);
                own.minStacks = 1;
                own.playersOnly = true;
                MechanicRef soak = Mechanic::Soak(_owner, f.at, _spec.radius, count, Ms(_spec.castMs));
                if (soak.IsValid())
                {
                    soak.Eligible(own).Color(MarkerColor(f.color)).ZTolerance(UldamanRework::kSameFloorYd)
                        .Tag(_tags.soak).OnResolve([weak](BossMechanics::ResolveResult const& r)
                        {
                            if (std::shared_ptr<HammerSink> sink = weak.lock())
                                sink->results.push_back({ r.mechanicId, r.hits });
                        });
                    if (_spec.within)
                        soak.Within(*_spec.within);
                    f.soak = soak.Handle();
                }

                BossMechanics::Eligibility other;
                other.auraSpell = AuraOf(f.color);
                other.maxStacks = 0;
                other.playersOnly = true;   // a pet carries no color: never "the other color"
                MechanicRef zone = Mechanic::Circle(_owner, f.at, _spec.radius, Ms(_spec.castMs));
                if (zone.IsValid())
                {
                    zone.Damage(_spec.otherColorPct).TankDamage(_spec.otherColorPct).Spell(OtherColorSpellOf(f.color))
                        .Eligible(other).NoTelegraph().ZTolerance(UldamanRework::kSameFloorYd).Tag(_tags.zone);
                    if (_spec.weakenOtherColor)
                        zone.Weakened();
                    if (_spec.within)
                        zone.Within(*_spec.within);
                    f.zone = zone.Handle();
                }
            }

            ObjectGuid SpawnDisc(Color color, Position const& at)
            {
                if (!_map)
                    return ObjectGuid::Empty;
                uint32 const life = _spec.castMs + kHammerResolveGraceMs + 2000;
                TempSummon* disc = _map->SummonCreature(UldamanRework::NPC_RUNE_STALKER, at, nullptr, life);
                if (!disc)
                    return ObjectGuid::Empty;
                disc->SetReactState(REACT_PASSIVE);
                disc->SetDisplayId(DiscDisplayOf(color), DiscScale(_spec.radius));   // one call (rule 4)
                return disc->GetGUID();
            }

            Creature* DiscOf(Flight const& f) const
            {
                return (_map && !f.disc.IsEmpty()) ? _map->GetCreature(f.disc) : nullptr;
            }

            // The players of its color inside by the script's geometry (the fallback; the same rule as the Soak).
            std::vector<ObjectGuid> InsideByGeometry(Flight const& f) const
            {
                std::vector<ObjectGuid> out;
                for (Player* p : FightPlayersOf(_owner))
                    if (AuraColor(p) == f.color && p->GetExactDist2d(f.at.GetPositionX(), f.at.GetPositionY())
                        <= _spec.radius && std::fabs(p->GetPositionZ() - f.at.GetPositionZ())
                        <= UldamanRework::kSameFloorYd)
                        out.push_back(p->GetGUID());
                return out;
            }

            void Resolve(Flight& f, std::vector<ObjectGuid> const* hits, char const* by)
            {
                f.done = true;
                if (!OwnerLive())
                {
                    Drop(f);
                    return;
                }
                std::vector<ObjectGuid> const inside = hits ? *hits : InsideByGeometry(f);
                std::vector<Player*> soakers;
                for (ObjectGuid const& g : inside)
                    if (Player* p = ObjectAccessor::GetPlayer(_map, g))
                        if (Counts(p) && AuraColor(p) == f.color)
                            soakers.push_back(p);
                HammerOutcome const outcome = HammerOutcomeFor(uint32(soakers.size()), _spec.soakPct,
                    _spec.unsoakedPct);
                std::vector<Player*> const struck = outcome.unsoaked ? FightPlayersOf(_owner) : soakers;
                std::string detail;
                for (Player* p : struck)
                {
                    int32 const amount = int32(DungeonKit::RefFlatOn(_owner, p, outcome.pctEach));
                    if (amount > 0)
                        _owner->CastCustomSpell(p, ShareSpellOf(f.color), &amount, nullptr, nullptr, true);
                    detail += Acore::StringFormat(" {}:{}", p->GetName(), amount);
                }
                if (Creature* disc = DiscOf(f))
                {
                    disc->CastSpell(disc, SPELL_HAMMER_BURST_LOOK, true);
                    disc->DespawnOrUnsummon(1000ms);
                }
                ++_resolved;
                if (outcome.unsoaked)
                    ++_unsoaked;
                LogMl(_spec.bossKey, outcome.unsoaked ? "hammer-unsoaked" : "hammer-split", Acore::StringFormat(
                    "color={} by={} soakers={} pct={:.1f} struck={}{}", ColorName(f.color), by, soakers.size(),
                    outcome.pctEach, struck.size(), detail));
            }

            void Drop(Flight& f)
            {
                if (OwnerLive())
                {
                    if (f.soak)
                        Mechanic::Cancel(_owner, f.soak);
                    if (f.zone)
                        Mechanic::Cancel(_owner, f.zone);
                }
                if (Creature* disc = DiscOf(f))
                    disc->DespawnOrUnsummon();
                f.soak = {};
                f.zone = {};
                f.disc = ObjectGuid::Empty;
                f.done = true;
            }

            Creature* _owner;
            Map* _map;
            InfusionFrame& _colors;
            HammerSpec _spec;
            HammerTags _tags;
            std::shared_ptr<HammerSink> _sink;
            std::vector<Flight> _flights;
            uint32 _casts = 0;
            uint32 _resolved = 0;
            uint32 _unsoaked = 0;
            uint32 _refused = 0;
        };
    }

    std::unique_ptr<MakersHammer> MakeMakersHammer(Creature* owner, InfusionFrame& colors, HammerSpec const& spec)
    {
        return std::make_unique<MakersHammerImpl>(owner, colors, spec);
    }
}
