/*
 * mod-dungeon-bosses, Molten Core D7: Sulfuron Harbinger (12098, boss_sulfuron_rework) with four Flamewaker Priests
 * (11662, npc_mcore_flamewaker_priest). Build spec: docs/dungeons/molten-core-sulfuron-harbinger-rework.md; HANDOFF
 * 3.5 to 3.8, 3.12, section 10. Numbers and rules in SulfuronLogic.h; data in apps/dbc-tools
 * source/npcs/molten_core/sulfuron.py; texts and the spell clicks in rev_sulfuron_molten_core.sql.
 *
 *   N1  Flame Spear: every 15 s from 0:05 (from 6:00 every 5 s), 1 per 20 players, tanks included: 8 yd, 2 s, 40%.
 *   N2  Standard: it stays: 10% every 2 s within 10 yd; flamewakers within 10 yd are Inspired (twice the attack and
 *       cast speed, +25% damage) until 5 s after they leave.
 *   N3  The pull: a 2 s click for 30%; the spear flies at the puller's target, else the nearest priest. A priest loses
 *       a tenth of its health, cannot cast for 10 s and takes 50% more; he takes 10% more.
 *   N4  Rallying Shout: every 10 s, 5% to everyone and 2% more a standing standard (heroic at 40: 1%).
 *   N5  Hand of Ragnaros: every 30 s, 2 s, 30% and a throw within 10 yd, his tank spared.
 *   N6  Shadow Word: Pain: every 15 s, 1 per 5 players between the priests; it ends with the last of them.
 *   N7  Impale: after the last priest, every 20 s, 60% on his tank, double while Impaled; the tanks trade each time.
 *   N8  Dark Mending: the kick; 15% of a priest, 3% of him. Dark Strike as stock.
 *   H8  A pulled spear stays in its target for 10 s, then falls at its feet as a standard again.
 *   H9  Fire, Shadow, Fire, Force: a Shadow standard mends flamewakers, in a priest it stops casts and healing, in him
 *       it halves the next Shout; a Force standard throws players back every 5 s, in a target it halves the attack
 *       speed and bars Inspire.
 *   H10 Pierced stacks from Fire spears: +25% each on a priest, +10% each on him.
 *
 * The spears are KT-MC's Standards, one per kind. Their fire is this file's own ZoneSet: the helper lights its circle
 * the moment a spear lands, 2 yd wider than the spear's own circle, so whoever stepped just clear of the spear burned
 * at once (the drill's row 1607). Here the ring shows 2 s before the first burn.
 *
 * Every firing logs one line "mc sulfuron <mechanic> hp=.. ..."; the end logs the counters.
 * `.dbtest mc sulfuron info|state|spear [0-2]|hand|shout|pain|impale|turn`.
 *
 * Mirrored stock code (AGENTS.md credit rule): the priests' Dark Strike and Dark Mending timers and the kit follow
 * src/server/scripts/EasternKingdoms/BlackrockMountain/MoltenCore/boss_sulfuron_harbinger.cpp (boss_sulfuron,
 * npc_flamewaker_priest); its authors are listed in the D7 report.
 */

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "ChatCommand.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitFields.h"
#include "DungeonKitLink.h"
#include "DungeonKitRaidCount.h"
#include "DungeonKitRingLogic.h"
#include "InstanceScript.h"
#include "Map.h"
#include "MechanicDescriptor.h"
#include "MoltenCoreKit.h"
#include "MoltenCoreRework.h"
#include "MoltenCoreShared.h"
#include "MoltenCoreTestCommand.h"
#include "BrandsLogic.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "Random.h"
#include "ScriptedCreature.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "StringFormat.h"
#include "SulfuronLogic.h"
#include <algorithm>
#include <array>
#include <memory>
#include <string>
#include <vector>

using namespace Acore::ChatCommands;

namespace
{
    using namespace McSulfuron;
    using BossMechanics::MechanicHandle;
    using BossMechanics::MechanicRef;

    uint8 constexpr kSchoolPhysical = 0;
    uint8 constexpr kSchoolFire = 2;

    Milliseconds Ms(uint32 ms)
    {
        return Milliseconds(ms);
    }

    bool Lives(Creature const* c)
    {
        return c && c->IsInWorld() && c->IsAlive() && !c->IsInEvadeMode();
    }

    bool IsInspired(Unit const* unit)
    {
        return unit && unit->HasAura(SPELL_INSPIRED);
    }

    // A priest a spear keeps from casting (normal: any spear; heroic: a Shadow spear).
    bool Silenced(Unit const* priest)
    {
        return priest->HasAura(SPELL_PIERCED_PRIEST) || priest->HasAura(SPELL_SHADOWED);
    }

    // What the registry's callbacks hand the next update (never act inside a resolve; guids only).
    struct HitQueue
    {
        uint32 fight = 0;
        std::vector<ObjectGuid> thrown;
    };

    // A standing spear, beside the kit's own record: its fire and its ground look are ours.
    struct Planted
    {
        ObjectGuid unit;
        ObjectGuid ground;
        ObjectGuid puller;
        Position at;
        Kind kind = Kind::Fire;
        uint32 circle = 0;
        uint32 ageMs = 0;           // a Force standard's rhythm
    };

    enum class Bar : uint8 { None, Shout, Hand, Impale };

    struct FightState
    {
        uint32 spearAt = Tune::kSpearFirstMs;
        uint32 shoutAt = Tune::kShoutFirstMs;
        uint32 handAt = Tune::kHandFirstMs;
        uint32 painAt = Tune::kPainFirstMs;
        uint32 impaleAt = 0;                // 0: priests live
        uint32 parkAt = 0;
        uint32 fallEmoteAt = 0;
        Bar bar = Bar::None;
        uint32 barEnd = 0;
        bool wall = false;
        bool turned = false;

        std::vector<ObjectGuid> priests;    // the kill order
        std::array<uint32, kPriests> priestHealth{};
        std::vector<Planted> planted;
        Lodge lodge;
        std::vector<MechanicHandle> parks;
        MechanicHandle burn;

        // counters
        uint32 spears = 0;
        uint32 standards = 0;
        uint32 pulls = 0;
        uint32 falls = 0;
        uint32 shouts = 0;
        uint32 hands = 0;
        uint32 thrown = 0;
        uint32 pains = 0;
        uint32 impales = 0;
        uint32 mends = 0;
        uint32 pulses = 0;
        uint32 peakStanding = 0;
        uint32 peakPierced = 0;
    };

    struct boss_sulfuron_rework : public MoltenCoreKit::McRaidBossAI
    {
        explicit boss_sulfuron_rework(Creature* creature) : McRaidBossAI(creature, kSlot),
            _queue(std::make_shared<HitQueue>())
        {
            _arena.Configure(ArenaFor(kSlot), LeashOptions(kBossKeys[kSlot]));
        }

        // ---- what the priests' AI asks ------------------------------------------------------------------------------

        void PriestDied(Creature* priest)
        {
            if (!InFight())
                return;
            _f.lodge.Loosen(priest->GetGUID().GetRawValue());
            uint32 const left = uint32(Priests().size());
            Log("priest-dead", Acore::StringFormat("left={}", left));
            if (!left && !_f.turned)
                Turn();
        }

        // The friend Dark Mending would help most (never the priest itself, as stock; never one a spear keeps from
        // being healed); null: all are whole.
        Creature* MendTarget(Creature const* priest)
        {
            Creature* best = nullptr;
            for (Creature* c : FightEnemies())
                if (c != priest && !c->IsFullHealth() && !c->HasAura(SPELL_SHADOWED)
                    && priest->GetExactDist(c) <= Tune::kMendRangeYd
                    && (!best || c->GetHealthPct() < best->GetHealthPct()))
                    best = c;
            return best;
        }

        void NoteMend(Creature const* priest, Creature const* target)
        {
            ++_f.mends;
            LogCycle("dark-mending", Acore::StringFormat("target={} inspired={}", target->GetEntry(),
                IsInspired(priest) ? 1 : 0));
        }

        // ---- `.dbtest mc sulfuron` ----------------------------------------------------------------------------------

        void TestSpear(Kind kind) { Volley(FightMs(), kind); }
        void TestShout() { _f.shoutAt = 0; }
        void TestHand() { _f.handAt = 0; }
        void TestPain() { Pain(); }
        void TestImpale() { _f.impaleAt = std::max<uint32>(1, FightMs()); }

        void TestTurn()
        {
            for (Creature* priest : Priests())
                Unit::Kill(me, priest);
        }

        std::string FightLine() const
        {
            return Acore::StringFormat("priests={} standing={} lodged={} bar={} turned={} spear={}s shout={}s hand={}s "
                "pain={}s impale={}s {}", Priests().size(), _f.planted.size(), _f.lodge.Size(), uint32(_f.bar),
                _f.turned ? 1 : 0, _f.spearAt / 1000, _f.shoutAt / 1000, _f.handAt / 1000, _f.painAt / 1000,
                _f.impaleAt / 1000, Counters());
        }

    protected:
        // ---- the frame's hooks --------------------------------------------------------------------------------------

        bool BrandBusy(uint32 /*brand*/) const override
        {
            return MoltenCoreKit::InWindows(MoltenCoreKit::kBusySulfuron, FightMs());
        }

        std::vector<Creature*> FightEnemies() override
        {
            std::vector<Creature*> out = Priests();
            if (Lives(me))
                out.push_back(me);
            return out;
        }

        std::vector<uint32> MarkAuras() const override { return { SPELL_IMPALED }; }

        void FightAuras(std::vector<uint32>& spells) const override
        {
            spells.push_back(SPELL_PAIN);
            spells.push_back(SPELL_IMPALED);
        }

        // The standards and their ground never fight.
        bool ZoneSummon(Creature* /*summon*/) const override { return false; }

        std::string KillDetail() const override { return Counters(); }

        void OnPull(Unit* who) override
        {
            _f = FightState{};
            ++_queue->fight;
            _queue->thrown.clear();
            _arena.Engage(me);

            GatherPriests();
            for (Creature* priest : Priests())
            {
                Mechanic::TrackUnit(me, priest);
                DungeonKit::LinkPull(priest, who ? who : me->GetVictim());
            }
            KeepPriestHealth();

            _f.burn = Mechanic::ZoneSet(me, BossMechanics::ZoneSets::Spec().Tick(Ms(Tune::kBurnTickMs)))
                .Damage(Tune::kBurnPct).TankDamage(Tune::kBurnPct).School(kSchoolFire).Spell(SPELL_STANDARD_BURN)
                .Color(BossMechanics::Color::Orange).Tag(TAG_BURN).Handle();
            for (std::size_t i = 0; i < kKinds; ++i)
                Arm(Kind(i), Tune::kSpearPct);

            Describe();
            RenewParks();
            Log("plan", Acore::StringFormat("priests={} volley={} pain={} priest_hp={}", _f.priests.size(),
                Targets(Tune::kSpearPerPlayers), Targets(Tune::kPainPerPlayers), _f.priestHealth[0]));
        }

        void OnBeat() override
        {
            KeepPriestHealth();
            _f.peakStanding = std::max(_f.peakStanding, uint32(_f.planted.size()));
            if (Heroic())
                ShadowMends();
        }

        void UpdateFight(uint32 diff) override
        {
            if (!_arena.Update(me, diff))
                return;
            uint32 const now = FightMs();
            for (MoltenCoreKit::Standards& s : _standards)
                s.Update(me, diff);
            SyncPlanted();
            UpdateLodged(diff, now);
            UpdateForce(diff);
            ThrowCaught();

            if (now >= _f.spearAt)
            {
                Volley(now);
                _f.spearAt = SpearAfter(now);
            }
            if (now >= _f.painAt)
            {
                Pain();
                _f.painAt = After(now, Tune::kPainFirstMs, Tune::kPainEveryMs);
            }
            if (now >= _f.parkAt)
                RenewParks();
            UpdateBar(now);

            if (me->HasUnitState(UNIT_STATE_CASTING))
                return;
            DoMeleeAttackIfReady();
        }

        void OnFightEnd(DungeonKit::Raid::FightEnd /*why*/) override
        {
            LogSummary(me, kBossKeys[kSlot], Counters());
            for (MoltenCoreKit::Standards& s : _standards)
                s.Clear(me);
            for (MechanicHandle const& h : _f.parks)
                Mechanic::Cancel(me, h);
            if (_f.burn)
                Mechanic::Cancel(me, _f.burn);
            StripSpears(me);
            for (ObjectGuid const& guid : _f.priests)
                if (Creature* priest = ObjectAccessor::GetCreature(*me, guid))
                    StripSpears(priest);
            ++_queue->fight;            // whatever a callback still holds is stale
            _queue->thrown.clear();
            _arena.Reset();
            _f = FightState{};
        }

        void OnKill(Unit* /*killer*/) override
        {
            AddLoot(BossListRef(kSlot, Heroic()));
        }

    private:
        // ---- the four priests ---------------------------------------------------------------------------------------

        void GatherPriests()
        {
            std::vector<Creature*> found;
            if (instance)
                instance->DoForAllMinions(kSlot, [&found](Creature* c)
                {
                    if (c->GetEntry() == NPC_FLAMEWAKER_PRIEST)
                        found.push_back(c);
                });
            std::sort(found.begin(), found.end(), [](Creature const* a, Creature const* b)
            {
                return a->GetSpawnId() < b->GetSpawnId();
            });
            if (found.size() > kPriests)
                found.resize(kPriests);
            for (Creature* c : found)
                _f.priests.push_back(c->GetGUID());
            if (found.size() != kPriests)
                Log("priests", Acore::StringFormat("warning=found-{}", found.size()));
        }

        // The living ones, in kill order.
        std::vector<Creature*> Priests() const
        {
            std::vector<Creature*> out;
            for (ObjectGuid const& guid : _f.priests)
                if (Creature* c = ObjectAccessor::GetCreature(*me, guid); Lives(c))
                    out.push_back(c);
            return out;
        }

        // Health per player x the held count at the test scale. Looked at every second: one that rose at the pull
        // takes its template's health again in its own next update.
        void KeepPriestHealth()
        {
            uint32 const full = DungeonKit::RaidCount::HealthFor(Held(),
                Heroic() ? Tune::kPriestHealthHeroic : Tune::kPriestHealth);
            for (std::size_t i = 0; i < _f.priests.size(); ++i)
            {
                Creature* priest = ObjectAccessor::GetCreature(*me, _f.priests[i]);
                if (!Lives(priest) || (_f.priestHealth[i] && priest->GetMaxHealth() == _f.priestHealth[i]))
                    continue;
                ApplyAddHealth(priest, full);
                _f.priestHealth[i] = priest->GetMaxHealth();
            }
        }

        // ---- N1, N2 the spears --------------------------------------------------------------------------------------

        MoltenCoreKit::Standards& Of(Kind kind) { return _standards[std::size_t(kind)]; }

        // One kit object a kind. `pct` is the spear's hit with Inspire in it.
        void Arm(Kind kind, float pct)
        {
            MoltenCoreKit::StandardSpec spec;
            spec.key = kBossKeys[kSlot];
            spec.spearRadius = Tune::kSpearYd;
            spec.spearWarnMs = Tune::kSpearWarnMs;
            spec.spearPct = pct;
            spec.spearSpell = SPELL_SPEAR_HIT;
            spec.spearTag = TAG_SPEAR;
            spec.entry = StandardOf(kind);
            spec.lifeMs = 0;
            spec.burnRadius = Tune::kStandardYd;
            spec.burnPct = 0.f;                         // ours (_f.burn), with a warning
            spec.inspireSpell = SPELL_INSPIRED;
            spec.inspireYd = Tune::kStandardYd;
            spec.inspireLingerMs = Tune::kInspireLingerMs;
            spec.lookSpell = SPELL_STANDARD_FIRE;
            spec.pullSpell = SPELL_PULL;
            spec.pullMs = Tune::kPullMs;
            spec.pullPct = Tune::kPullPct;
            spec.pullHitSpell = SPELL_PULL_HIT;
            spec.pullTag = TAG_PULL;
            spec.botsAfterMs = Tune::kBotsAfterMs;
            if (kind == Kind::Shadow)
                spec.flightSpell = SPELL_SHADOW_FLIGHT;
            // Whom the standard Inspires: never one with a Force spear in it.
            spec.enemies = [this]()
            {
                std::vector<Creature*> side = FightEnemies();
                std::erase_if(side, [](Creature const* c) { return c->HasAura(SPELL_FORCED); });
                return side;
            };
            spec.pickPuller = [this](Creature* standard) { return PickPuller(standard); };
            spec.pickTarget = [this, kind](Player* puller, Creature* standard)
            {
                return ChooseTarget(puller, standard, kind);
            };
            spec.onPlant = [this, kind](Creature* standard) { Stands(standard, kind); };
            spec.onPierce = [this, kind](ObjectGuid puller, Creature* target) { Pierce(puller, target, kind); };
            Of(kind).Configure(std::move(spec));
        }

        void Volley(uint32 now, std::optional<Kind> only = {})
        {
            if (now >= Tune::kWallMs && !_f.wall)
            {
                _f.wall = true;
                LogCycle("wall", "spears every 5 s");
            }
            std::vector<Player*> const targets = RandomPlayers(me, kSlot, Targets(Tune::kSpearPerPlayers));
            if (targets.empty())
                return;
            float const pct = Inspired(Tune::kSpearPct, IsInspired(me));
            uint32 thrown = 0;
            std::string kinds;
            for (Player* target : targets)
            {
                if (_f.planted.size() + _f.lodge.Size() + thrown >= Tune::kSpearsCeiling)
                {
                    Log("spear", Acore::StringFormat("held-back=ceiling in-play={}", Tune::kSpearsCeiling));
                    break;
                }
                Kind const kind = only ? *only : KindOf(_f.spears, Heroic());
                Arm(kind, pct);
                if (!Of(kind).Throw(me, target))
                    continue;
                if (!thrown)
                    Talk(EMOTE_SPEAR);      // never at the ceiling, where none flies
                ++_f.spears;
                ++thrown;
                kinds += Acore::StringFormat("{}{}", kinds.empty() ? "" : "+", NameOf(kind));
            }
            LogCycle("spear", Acore::StringFormat("n={} kinds={} pct={:.0f} standing={}", thrown, kinds, pct,
                _f.planted.size()));
        }

        // From the kit's Update: a spear stands. Its ring shows now and burns `kBurnWarnMs` later.
        void Stands(Creature* standard, Kind kind)
        {
            Planted p;
            p.unit = standard->GetGUID();
            p.at = standard->GetPosition();
            p.kind = kind;
            p.circle = Mechanic::ZoneSetAdd(me, _f.burn, p.at, Tune::kStandardYd, Ms(Tune::kBurnWarnMs));
            if (kind == Kind::Shadow)
                standard->CastSpell(standard, SPELL_SHADOW_GROUND, true);
            else if (kind == Kind::Force)
                if (Creature* disc = me->SummonCreature(NPC_FORCE_GROUND, p.at, TEMPSUMMON_MANUAL_DESPAWN))
                {
                    disc->SetReactState(REACT_PASSIVE);
                    p.ground = disc->GetGUID();
                }
            _f.planted.push_back(p);
            ++_f.standards;
            _f.parkAt = 0;              // the tanks' spots are picked again round it, in this same update
        }

        // A standard that was pulled takes its fire and its ground along.
        void SyncPlanted()
        {
            std::vector<ObjectGuid> standing;
            for (MoltenCoreKit::Standards const& s : _standards)
                for (ObjectGuid const& guid : s.Standing())
                    standing.push_back(guid);
            std::erase_if(_f.planted, [this, &standing](Planted const& p)
            {
                if (std::find(standing.begin(), standing.end(), p.unit) != standing.end())
                    return false;
                if (p.circle)
                    Mechanic::ZoneSetRemove(me, _f.burn, p.circle);
                if (p.ground)
                    if (Creature* disc = ObjectAccessor::GetCreature(*me, p.ground))
                        disc->DespawnOrUnsummon();
                return true;
            });
        }

        bool NearStandard(WorldObject const* who, ObjectGuid const& but = ObjectGuid::Empty) const
        {
            return std::any_of(_f.planted.begin(), _f.planted.end(), [who, &but](Planted const& p)
            {
                return p.unit != but && p.at.GetExactDist2d(who) <= Tune::kStandardYd;
            });
        }

        // ---- N3 the pull --------------------------------------------------------------------------------------------

        // The bot sent: the nearest damage dealer with the health for it, nobody twice, nobody under the Hand.
        Player* PickPuller(Creature* standard)
        {
            uint32 const now = FightMs();
            bool const handNear = _f.bar == Bar::Hand || (_f.handAt > now
                && _f.handAt - now <= Tune::kPullMs + Tune::kHandCastMs);
            if (handNear && me->GetExactDist2d(standard) <= Tune::kHandYd + 2.f)
                return nullptr;
            Player* best = nullptr;
            for (Player* p : MoltenCoreKit::LivingPlayers(standard, 60.f))
            {
                if (!IsBotPlayer(p) || p->HasTankSpec() || p->HasHealSpec() || OutOfPlay(p)
                    || p->GetHealthPct() < Tune::kPullerMinHealthPct || p->HasUnitState(UNIT_STATE_CONTROLLED))
                    continue;
                if (std::any_of(_f.planted.begin(), _f.planted.end(), [p, standard](Planted const& one)
                    { return one.puller == p->GetGUID() && one.unit != standard->GetGUID(); }))
                    continue;
                if (!best || standard->GetExactDist2d(p) < standard->GetExactDist2d(best))
                    best = p;
            }
            for (Planted& p : _f.planted)
                if (p.unit == standard->GetGUID())
                    p.puller = best ? best->GetGUID() : ObjectGuid::Empty;
            return best;
        }

        Creature* ChooseTarget(Player* puller, Creature* standard, Kind kind)
        {
            std::vector<Body> bodies;
            for (Creature* c : FightEnemies())
            {
                Body b;
                b.id = c->GetGUID().GetRawValue();
                b.him = c == me;
                b.yd = standard->GetExactDist2d(c);
                b.mending = c->FindCurrentSpellBySpellId(SPELL_DARK_MENDING) != nullptr;
                b.shadowed = _f.lodge.Count(b.id, Kind::Shadow) > 0;
                b.forced = _f.lodge.Count(b.id, Kind::Force) > 0;
                b.nearStandard = NearStandard(c, standard->GetGUID());
                bodies.push_back(b);
            }
            uint64 const chosen = puller ? puller->GetTarget().GetRawValue() : 0;
            uint64 const pick = PickFor(bodies, kind, chosen, puller && IsBotPlayer(puller));
            for (Creature* c : FightEnemies())
                if (c->GetGUID().GetRawValue() == pick)
                    return c;
            return nullptr;
        }

        // From the kit's Update: the spear arrived (null: its target died under way).
        void Pierce(ObjectGuid puller, Creature* target, Kind kind)
        {
            ++_f.pulls;
            bool const heroic = Heroic();
            if (!target)
            {
                if (!heroic)
                    return;
                target = me;            // no spear is ever lost
            }
            bool const him = target == me;
            if (heroic)
            {
                _f.lodge.Add(target->GetGUID().GetRawValue(), kind);
                Refresh(target);
                if (him && kind == Kind::Shadow && _f.lodge.Count(me->GetGUID().GetRawValue(), kind) == 1)
                    me->AddAura(SPELL_VOICE_BOUND, me);
            }
            else if (him)
                DungeonKit::AddStacks(me, SPELL_PIERCED_HIM, 1, me, 1);
            else
                me->AddAura(SPELL_PIERCED_PRIEST, target);
            if (!him && Silenced(target))
                target->InterruptNonMeleeSpells(false);
            LogCycle("pierce", Acore::StringFormat("target={} kind={} stacks={}", target->GetEntry(), NameOf(kind),
                heroic ? _f.lodge.Count(target->GetGUID().GetRawValue(), Kind::Fire) : 1));
            // The health it takes last: it may be what kills the priest.
            if (!him)
            {
                Unit* by = ObjectAccessor::GetPlayer(*me, puller);
                Unit::DealDamage(by ? by : me, target, target->CountPctFromMaxHealth(int32(PierceLossPct(heroic))),
                    nullptr, DIRECT_DAMAGE, SPELL_SCHOOL_MASK_FIRE, nullptr, false);
            }
        }

        // ---- H8 to H10 ----------------------------------------------------------------------------------------------

        // The auras of the spears standing in `target` now.
        void Refresh(Creature* target)
        {
            uint64 const id = target->GetGUID().GetRawValue();
            bool const him = target == me;
            uint32 const fire = std::min(_f.lodge.Count(id, Kind::Fire), Tune::kPiercedCeiling);
            uint32 const spell = him ? SPELL_PIERCED_HIM : SPELL_PIERCED_PRIEST_H;
            uint32 const have = DungeonKit::Stacks(target, spell);
            if (fire != have)
                DungeonKit::AddStacks(target, spell, int32(fire) - int32(have), me, Tune::kPiercedCeiling);
            _f.peakPierced = std::max(_f.peakPierced, fire);
            Keep(target, SPELL_FORCED, _f.lodge.Count(id, Kind::Force) > 0);
            if (target->HasAura(SPELL_FORCED))
                target->RemoveAurasDueToSpell(SPELL_INSPIRED);
            if (!him)
                Keep(target, SPELL_SHADOWED, _f.lodge.Count(id, Kind::Shadow) > 0);
            else if (!_f.lodge.Count(id, Kind::Shadow))
                me->RemoveAurasDueToSpell(SPELL_VOICE_BOUND);
        }

        void Keep(Creature* target, uint32 spell, bool on)
        {
            if (on && !target->HasAura(spell))
                me->AddAura(spell, target);
            else if (!on)
                target->RemoveAurasDueToSpell(spell);
        }

        void UpdateLodged(uint32 diff, uint32 now)
        {
            if (!_f.lodge.Size())
                return;
            if (_f.lodge.SoonestMs() <= Tune::kFallEmoteMs && now >= _f.fallEmoteAt)
            {
                Talk(EMOTE_FALL);
                _f.fallEmoteAt = now + Tune::kForceEveryMs;
            }
            std::vector<Lodge::Spear> const fallen = _f.lodge.Update(diff);
            if (fallen.empty())
                return;
            for (Lodge::Spear const& s : fallen)
            {
                Creature* target = ObjectAccessor::GetCreature(*me, ObjectGuid(s.target));
                if (Lives(target))
                    Refresh(target);
                Of(s.kind).Plant(me, target ? target->GetPosition() : me->GetPosition());
            }
            _f.falls += uint32(fallen.size());
            LogCycle("fall", Acore::StringFormat("n={} lodged={} standing={}", fallen.size(), _f.lodge.Size(),
                _f.planted.size()));
        }

        void ShadowMends()
        {
            for (Creature* c : FightEnemies())
            {
                if (c->IsFullHealth() || c->HasAura(SPELL_SHADOWED))
                    continue;
                bool const near = std::any_of(_f.planted.begin(), _f.planted.end(), [c](Planted const& p)
                {
                    return p.kind == Kind::Shadow && p.at.GetExactDist2d(c) <= Tune::kStandardYd;
                });
                if (!near)
                    continue;
                int32 const amount = int32(c->CountPctFromMaxHealth(int32(Tune::kShadowMendPct)));
                c->CastCustomSpell(c, SPELL_SHADOW_MENDING, &amount, nullptr, nullptr, true);
            }
        }

        // Each Force standard on its own clock, so its pull can be timed.
        void UpdateForce(uint32 diff)
        {
            GuidSet gone;
            for (Planted& p : _f.planted)
            {
                if (p.kind != Kind::Force)
                    continue;
                p.ageMs += diff;
                if (p.ageMs < Tune::kForceEveryMs)
                    continue;
                p.ageMs = 0;
                Creature* standard = ObjectAccessor::GetCreature(*me, p.unit);
                if (!standard)
                    continue;
                standard->CastSpell(standard, SPELL_FORCE_PULSE, true);
                uint32 n = 0;
                for (Player* player : MoltenCoreKit::LivingPlayers(standard, Tune::kStandardYd))
                    if (gone.insert(player->GetGUID()).second)
                    {
                        ThrowBack(player, p.at, Tune::kForceThrowYd);
                        ++n;
                    }
                ++_f.pulses;
                Log("force-pulse", Acore::StringFormat("thrown={}", n));
            }
        }

        void ThrowBack(Player* player, Position const& from, float yd)
        {
            player->KnockbackFrom(from.GetPositionX(), from.GetPositionY(),
                DungeonKit::PushSpeedXY(yd, Tune::kThrowSpeedZ), Tune::kThrowSpeedZ);
        }

        void StripSpears(Creature* c)
        {
            for (uint32 spell : { SPELL_INSPIRED, SPELL_PIERCED_PRIEST, SPELL_PIERCED_HIM, SPELL_PIERCED_PRIEST_H,
                SPELL_SHADOWED, SPELL_FORCED, SPELL_VOICE_BOUND })
                c->RemoveAurasDueToSpell(spell);
        }

        // ---- N6 -----------------------------------------------------------------------------------------------------

        void Pain()
        {
            std::vector<Creature*> casters = Priests();
            std::erase_if(casters, [](Creature const* c) { return Silenced(c); });
            if (casters.empty())
                return;
            DungeonKit::PickRule rule = RandomPlayerRule(me, kSlot);
            for (Player* p : MoltenCoreKit::LivingPlayers(me, 100.f))
                if (p->HasAura(SPELL_PAIN))
                    rule.exclude.push_back(p->GetGUID().GetRawValue());
            std::vector<Player*> const targets = DungeonKit::PickPlayers(me, rule, Targets(Tune::kPainPerPlayers));
            for (std::size_t i = 0; i < targets.size(); ++i)
            {
                Creature* priest = casters[i % casters.size()];
                int32 const tick = int32(DungeonKit::RefFlatOn(me, targets[i], Inspired(Tune::kPainPct,
                    IsInspired(priest))));
                priest->CastCustomSpell(targets[i], SPELL_PAIN, &tick, nullptr, nullptr, true);
            }
            ++_f.pains;
            LogCycle("pain", Acore::StringFormat("n={} casters={}", targets.size(), casters.size()));
        }

        // ---- the bars: Rallying Shout, Hand of Ragnaros, Impale, one at a time --------------------------------------

        void UpdateBar(uint32 now)
        {
            if (_f.bar != Bar::None)
            {
                if (now < _f.barEnd)
                    return;
                Bar const done = _f.bar;
                _f.bar = Bar::None;
                if (done == Bar::Shout)
                    ShoutLands();
                else if (done == Bar::Impale)
                    ImpaleLands();
            }
            if (now >= _f.handAt)
            {
                _f.handAt = After(now, Tune::kHandFirstMs, Tune::kHandEveryMs);
                Hand(now);
            }
            // Never a thrust that would hold the Hand back.
            else if (_f.impaleAt && now >= _f.impaleAt && now + Tune::kImpaleCastMs <= _f.handAt)
            {
                _f.impaleAt = now + Tune::kImpaleEveryMs;
                if (!me->GetVictim())
                    return;
                Begin(Bar::Impale, SPELL_IMPALE_CAST, Tune::kImpaleCastMs, now);
            }
            else if (now >= _f.shoutAt)
            {
                _f.shoutAt = After(now, Tune::kShoutFirstMs, Tune::kShoutEveryMs);
                Begin(Bar::Shout, SPELL_SHOUT_CAST, Tune::kShoutCastMs, now, EMOTE_SHOUT);
            }
        }

        void Begin(Bar bar, uint32 spell, uint32 ms, uint32 now, std::optional<uint8> text = {})
        {
            _f.bar = bar;
            _f.barEnd = now + ms;
            DungeonKit::CastBar(me, spell, nullptr, text);
        }

        void ShoutLands()
        {
            bool const halved = me->HasAura(SPELL_VOICE_BOUND);
            me->RemoveAurasDueToSpell(SPELL_VOICE_BOUND);
            GuidSet raid;
            // The room's edge is no shelter for whoever fights him; one who does not (running back from a death) is
            // left alone out there.
            for (Player* p : MoltenCoreKit::LivingPlayers(me, 150.f))
                if (!OutOfPlay(p) || me->IsInCombatWith(p))
                    raid.insert(p->GetGUID());
            DungeonKit::RegistryHitSpec hit;
            hit.pct = Inspired(ShoutPct(_f.planted.size(), halved, ShoutPerStandard(Heroic(), Held())),
                IsInspired(me));
            hit.tankPct = hit.pct;
            hit.school = kSchoolPhysical;
            hit.spellId = SPELL_SHOUT_HIT;
            hit.weakened = false;
            hit.tag = TAG_SHOUT;
            DungeonKit::RegistryHit(me, raid, hit);
            ++_f.shouts;
            LogCycle("shout", Acore::StringFormat("hit={} pct={:.1f} standing={} halved={}", raid.size(), hit.pct,
                _f.planted.size(), halved ? 1 : 0));
        }

        void Hand(uint32 now)
        {
            Begin(Bar::Hand, SPELL_HAND_CAST, Tune::kHandCastMs, now, EMOTE_HAND);
            float const pct = Inspired(Tune::kHandPct, IsInspired(me));
            std::weak_ptr<HitQueue> queue = _queue;
            uint32 const fight = _queue->fight;
            MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(me), Tune::kHandYd, Ms(Tune::kHandCastMs));
            ref.TankExempt().Damage(pct).TankDamage(pct).School(kSchoolFire).Spell(SPELL_HAND_HIT)
                .Color(BossMechanics::Color::Red).Tag(TAG_HAND)
                .OnHit([queue, fight](Unit* hit)
                {
                    if (std::shared_ptr<HitQueue> q = queue.lock(); q && q->fight == fight && hit && hit->IsPlayer())
                        q->thrown.push_back(hit->GetGUID());
                });
            ++_f.hands;
            LogCycle("hand", Acore::StringFormat("pct={:.0f}", pct));
        }

        void ThrowCaught()
        {
            std::vector<ObjectGuid> caught;
            caught.swap(_queue->thrown);
            for (ObjectGuid const& guid : caught)
                if (Player* p = ObjectAccessor::GetPlayer(*me, guid); p && p->IsAlive())
                {
                    ThrowBack(p, me->GetPosition(), Tune::kHandThrowYd);
                    ++_f.thrown;
                }
            if (!caught.empty())
                Log("hand-throw", Acore::StringFormat("n={}", caught.size()));
        }

        // The last priest fell: the curse ends with them, and he turns on his tank.
        void Turn()
        {
            _f.turned = true;
            _f.impaleAt = FightMs() + Tune::kImpaleFirstMs;
            for (MapReference const& ref : me->GetMap()->GetPlayers())
                if (Player* p = ref.GetSource())
                    p->RemoveAurasDueToSpell(SPELL_PAIN);
            Talk(EMOTE_IMPALE);
            RenewParks();
            LogCycle("turn", Acore::StringFormat("t={}s first_impale={}s", FightMs() / 1000, _f.impaleAt / 1000));
        }

        // On whoever he fights now, at any distance: a tank who steps back during the bar would else never be hit, and
        // the tanks would never trade.
        void ImpaleLands()
        {
            Unit* tank = me->GetVictim();
            if (!tank)
            {
                LogCycle("impale", "missed=no-victim");
                return;
            }
            bool const impaled = tank->HasAura(SPELL_IMPALED);
            DungeonKit::RegistryHitSpec hit;
            hit.pct = Inspired(ImpalePct(impaled), IsInspired(me));
            hit.tankPct = hit.pct;
            hit.school = kSchoolPhysical;
            hit.spellId = SPELL_IMPALE_HIT;
            hit.weakened = false;
            hit.tag = TAG_IMPALE;
            std::string const name = tank->GetName();
            if (tank->IsPlayer())
                DungeonKit::RegistryHit(me, { tank->GetGUID() }, hit);
            if (tank->IsAlive())
                me->AddAura(SPELL_IMPALED, tank);
            bool const swap = Mechanic::TauntSwapNow(me);
            ++_f.impales;
            LogCycle("impale", Acore::StringFormat("tank={} pct={:.0f} impaled={} swap={}", name, hit.pct,
                impaled ? 1 : 0, swap ? 1 : 0));
        }

        // ---- the bots -----------------------------------------------------------------------------------------------

        void Describe()
        {
            BossMechanics::Descriptor d;
            d.interrupts.emplace_back(uint32(NPC_FLAMEWAKER_PRIEST), uint32(SPELL_DARK_MENDING), uint8(2),
                Ms(Tune::kMendMinMs));
            d.dispels.emplace_back(uint32(SPELL_PAIN), uint8(2));
            // The kill order: the priests one by one, then him (0).
            int8 priority = int8(4 + _f.priests.size());
            for (ObjectGuid const& guid : _f.priests)
                d.targets.push_back(BossMechanics::TargetEntry::ForUnit(guid.GetRawValue(), priority--,
                    BossMechanics::Who::Dps).AoeOk());
            d.targets.emplace_back(uint32(NPC_FLAMEWAKER_PRIEST), int8(3), BossMechanics::Who::AssistTank);
            // Impale: an event at every thrust, never by stacks; the next thrust's event trades back.
            d.tauntSwaps.emplace_back(uint32(NPC_SULFURON_HARBINGER), uint32(SPELL_IMPALED), uint8(0));
            Mechanic::Describe(me, std::move(d));
        }

        // Only the bot the unit is on takes a Park, whatever its role; the tank role keeps the circle from being ground
        // that the others leave.
        MechanicHandle ParkAt(Unit const* unit, Vec2 const& spot, float yd, uint32 tag)
        {
            float const ground = me->GetMapHeight(spot.x, spot.y, me->GetPositionZ() + 5.f);
            float const z = ground > INVALID_HEIGHT ? ground : kHisSpot.z;
            MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(Position(spot.x, spot.y, z)), yd,
                Ms(Tune::kParkMs));
            BossMechanics::Eligibility tanks;
            tanks.roles = BossMechanics::Role::Tank;
            ref.Park(unit).ParkClear().NoTelegraph().Eligible(tanks).Within(FloorBounds(kSlot)).Tag(tag);
            return ref.Handle();
        }

        // His tank holds him east, the off tank the pack west, each on the nearest floor clear of every standard (a
        // full floor: the usual spot). With the priests down the tanks share him.
        void RenewParks()
        {
            for (MechanicHandle const& h : _f.parks)
                Mechanic::Cancel(me, h);
            _f.parks.clear();
            std::vector<Vec2> standards;
            for (Planted const& p : _f.planted)
                standards.push_back({ p.at.GetPositionX(), p.at.GetPositionY() });
            Arena const room = ArenaFor(kSlot);
            Vec2 const his = PickSpot(room, kHisSpot.XY(), kHisSpot.z, standards).value_or(kHisSpot.XY());
            Vec2 const pack = PickSpot(room, kPackSpot.XY(), kPackSpot.z, standards, his).value_or(kPackSpot.XY());
            _f.parks.push_back(ParkAt(me, his, Tune::kHisSpotYd, TAG_HIS_SPOT));
            for (Creature* priest : Priests())
                _f.parks.push_back(ParkAt(priest, pack, Tune::kPackSpotYd, TAG_PACK_SPOT));
            _f.parkAt = FightMs() + Tune::kParkRenewMs;
            Log("spots", Acore::StringFormat("his={:.0f},{:.0f} pack={:.0f},{:.0f} standards={}", his.x, his.y, pack.x,
                pack.y, standards.size()));
        }

        std::string Counters() const
        {
            return Acore::StringFormat("spears={} standards={} peak_standing={} pulls={} falls={} peak_pierced={} "
                "shouts={} hands={} thrown={} pains={} mends={} impales={} pulses={} wall={}", _f.spears, _f.standards,
                _f.peakStanding, _f.pulls, _f.falls, _f.peakPierced, _f.shouts, _f.hands, _f.thrown, _f.pains,
                _f.mends, _f.impales, _f.pulses, _f.wall ? 1 : 0);
        }

        FightState _f;
        std::array<MoltenCoreKit::Standards, kKinds> _standards;
        std::shared_ptr<HitQueue> _queue;
        DungeonKit::ArenaGuard _arena;
    };

    // ----------------------------------------------------------------------------------------------------------------
    // A Flamewaker Priest: Dark Strike on its tank, Dark Mending on the lowest friend. Its Shadow Word: Pain is cast
    // by the boss's script, for the four together.
    // ----------------------------------------------------------------------------------------------------------------

    struct npc_mcore_flamewaker_priest : public ScriptedAI
    {
        explicit npc_mcore_flamewaker_priest(Creature* creature) : ScriptedAI(creature) { }

        void Reset() override
        {
            _strikeMs = urand(Tune::kStrikeMinMs, Tune::kStrikeMaxMs);
            SetMend(urand(Tune::kMendFirstMinMs, Tune::kMendFirstMaxMs));
        }

        void JustEngagedWith(Unit* who) override
        {
            DungeonKit::LinkPull(Boss(), who);
            SetMend(urand(Tune::kMendFirstMinMs, Tune::kMendFirstMaxMs));
        }

        void JustDied(Unit* /*killer*/) override
        {
            if (boss_sulfuron_rework* fight = Fight())
                fight->PriestDied(me);
        }

        // One priest never leaves a running fight alone: it looks for anyone in the room first.
        void EnterEvadeMode(EvadeReason why) override
        {
            boss_sulfuron_rework* fight = Fight();
            if (fight && fight->InFight() && Boss()->GetVictim())
            {
                AttackStart(Boss()->GetVictim());
                if (me->GetVictim())
                    return;
            }
            ScriptedAI::EnterEvadeMode(why);
        }

        void UpdateAI(uint32 diff) override
        {
            NoAssist(me);
            if (!UpdateVictim())
                return;
            _strikeMs = _strikeMs > diff ? _strikeMs - diff : 0;
            _mendMs = _mendMs > diff ? _mendMs - diff : 0;
            NoteMendForBots();
            if (me->HasUnitState(UNIT_STATE_CASTING))
                return;
            if (!_mendMs && !Silenced(me))
                Mend();
            else if (!_strikeMs && !Silenced(me) && me->IsWithinMeleeRange(me->GetVictim()))
            {
                DoCastVictim(SPELL_STOCK_DARK_STRIKE);
                _strikeMs = urand(Tune::kStrikeMinMs, Tune::kStrikeMaxMs);
            }
            DoMeleeAttackIfReady();
        }

    private:
        Creature* Boss() const
        {
            InstanceScript* instance = McInstance(me);
            return instance ? instance->GetCreature(kSlot) : nullptr;
        }

        boss_sulfuron_rework* Fight() const
        {
            Creature* boss = Boss();
            return boss ? dynamic_cast<boss_sulfuron_rework*>(boss->AI()) : nullptr;
        }

        void SetMend(uint32 ms)
        {
            _mendMs = ms;
            _noted = false;
        }

        // The bots keep a kick for the next one. Only once his encounter runs: a priest is often pulled first.
        void NoteMendForBots()
        {
            if (_noted)
                return;
            boss_sulfuron_rework* fight = Fight();
            if (!fight || !fight->InFight())
                return;
            Mechanic::NoteNextCastIn(me, SPELL_DARK_MENDING, Ms(_mendMs));
            _noted = true;
        }

        void Mend()
        {
            boss_sulfuron_rework* fight = Fight();
            Creature* target = fight && fight->InFight() ? fight->MendTarget(me) : nullptr;
            if (!target)
            {
                SetMend(Tune::kMendRetryMs);
                return;
            }
            float const pct = target->GetEntry() == NPC_SULFURON_HARBINGER ? Tune::kMendHimPct : Tune::kMendPriestPct;
            int32 const amount = int32(target->CountPctFromMaxHealth(int32(pct)));
            me->CastCustomSpell(target, SPELL_DARK_MENDING, &amount, nullptr, nullptr, false);
            fight->NoteMend(me, target);
            SetMend(urand(Tune::kMendMinMs, Tune::kMendMaxMs));
        }

        uint32 _strikeMs = 0;
        uint32 _mendMs = 0;
        bool _noted = false;
    };

    // ----------------------------------------------------------------------------------------------------------------
    // `.dbtest mc sulfuron`
    // ----------------------------------------------------------------------------------------------------------------

    // His AI in a running fight, or an error.
    boss_sulfuron_rework* TestFight(ChatHandler* handler)
    {
        Creature* boss = McTest::FindBoss(handler, NPC_SULFURON_HARBINGER);
        if (!boss)
            return nullptr;
        auto* ai = dynamic_cast<boss_sulfuron_rework*>(boss->AI());
        if (ai && ai->InFight())
            return ai;
        handler->SendErrorMessage("Sulfuron Harbinger is not in a fight on this build's script.");
        return nullptr;
    }

    bool HandleState(ChatHandler* handler)
    {
        boss_sulfuron_rework* ai = TestFight(handler);
        if (!ai)
            return false;
        handler->SendSysMessage(ai->StateLine());
        handler->SendSysMessage(ai->FightLine());
        return true;
    }

    // 0 Fire, 1 Shadow, 2 Force (the last two are heroic's).
    bool HandleSpear(ChatHandler* handler, Optional<uint32> kind)
    {
        boss_sulfuron_rework* ai = TestFight(handler);
        if (!ai)
            return false;
        uint32 const k = kind.value_or(0);
        if (k >= kKinds || (k && !ai->Heroic()))
        {
            handler->SendErrorMessage("spear [0 Fire | 1 Shadow | 2 Force]; Shadow and Force on heroic only.");
            return false;
        }
        ai->TestSpear(Kind(k));
        return true;
    }

    template <void (boss_sulfuron_rework::*Fire)()>
    bool HandleFire(ChatHandler* handler)
    {
        boss_sulfuron_rework* ai = TestFight(handler);
        if (!ai)
            return false;
        (ai->*Fire)();
        return true;
    }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "", McTest::BossRun<kSlot>, SEC_GAMEMASTER, Console::No },
            { "info", McTest::BossInfo<kSlot>, SEC_GAMEMASTER, Console::No },
            { "state", HandleState, SEC_GAMEMASTER, Console::No },
            { "spear", HandleSpear, SEC_GAMEMASTER, Console::No },
            { "shout", HandleFire<&boss_sulfuron_rework::TestShout>, SEC_GAMEMASTER, Console::No },
            { "hand", HandleFire<&boss_sulfuron_rework::TestHand>, SEC_GAMEMASTER, Console::No },
            { "pain", HandleFire<&boss_sulfuron_rework::TestPain>, SEC_GAMEMASTER, Console::No },
            { "impale", HandleFire<&boss_sulfuron_rework::TestImpale>, SEC_GAMEMASTER, Console::No },
            { "turn", HandleFire<&boss_sulfuron_rework::TestTurn>, SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_sulfuron_rework()
{
    RegisterDungeonReworkCreatureAI(boss_sulfuron_rework, kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_mcore_flamewaker_priest, kInstanceScriptName);
    McTest::RegisterBoss(kBossKeys[kSlot], TestCommands());
}
