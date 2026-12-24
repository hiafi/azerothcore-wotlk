/*
 * mod-dungeon-bosses, Molten Core D8: Golemagg the Incinerator (11988) and his two Core Ragers (11672)
 * (docs/dungeons/molten-core-golemagg-rework.md; HANDOFF 3.2, 3.6, 3.7, 3.12, 7.7 j; numbers in GolemaggLogic.h).
 * McRaidBossAI (MoltenCoreKit.h) does the health per player, the pull, evade and kill lines, the reset, the carried
 * brands and the embers.
 *
 *   boss_golemagg_rework     rooted where he stands. Molten: Magma Splash circles, Sic at 10 s. Crusted: half damage
 *                            taken, Earthquakes. Pyroblast in both. The chains to the dogs, the wounds they give him,
 *                            the cracked crust and (heroic) Overheated are his: he owns every registry mechanic.
 *   npc_core_rager_rework    a dog: pulls with him, Mangles its tank, never dies while he fights. Its DamageTaken only
 *                            tells him; the heal and the wound come from his next update.
 *
 * Mirrored stock code (AGENTS.md credit rule): the dogs' refusal to die at half health, their Mangle, the 100 yd leash
 * and the Pyroblast timer come from src/server/scripts/EasternKingdoms/BlackrockMountain/MoltenCore/boss_golemagg.cpp
 * (untouched; authors from its git history: Andrius Peleckas, UltraNix, Nefertumm, Winfidonarleyan, Kargatum, Kitzunu,
 * Francesco Borzi, Yehonal, Andrew).
 */

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "BrandsLogic.h"
#include "Chat.h"
#include "ChatCommand.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitChain.h"
#include "DungeonKitFields.h"
#include "DungeonKitLink.h"
#include "GolemaggLogic.h"
#include "InstanceScript.h"
#include "Map.h"
#include "MechanicDescriptor.h"
#include "MoltenCoreKit.h"
#include "MoltenCoreKitIds.h"
#include "MoltenCoreRework.h"
#include "MoltenCoreShared.h"
#include "MoltenCoreTestCommand.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "Random.h"
#include "ScriptedCreature.h"
#include "SharedDefines.h"
#include "StringFormat.h"
#include "Unit.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <list>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

using namespace Acore::ChatCommands;

namespace
{
    using namespace McGolemagg;
    using BossMechanics::MechanicHandle;
    using BossMechanics::MechanicRef;

    float constexpr kRagerSearchYd = 200.f;
    float constexpr kRagerZoneYd = 150.f;       // the instance script's own (kRagerZoneYd)
    float constexpr kNoPickYd = 100000.f;       // no player qualifies: a hunt whose prey is gone just ends
    uint32 constexpr kAllPlayers = 80;
    float constexpr kQuakeZYd = 14.f;           // the floor falls and rises inside a wide Earthquake
    char constexpr kKey[] = "golemagg";

    Milliseconds Ms(uint32 ms)
    {
        return Milliseconds(ms);
    }

    struct boss_golemagg_rework : public MoltenCoreKit::McRaidBossAI
    {
        explicit boss_golemagg_rework(Creature* creature) : McRaidBossAI(creature, kSlot),
            _room(ArenaFor(kSlot)), _arena(ArenaFor(kSlot), LeashOptions(kKey)) { }

        // ---- the dogs' side ----

        // The dogs are held above half health and never leave the fight.
        bool HoldsDogs() const { return _holds; }

        bool Hunts(ObjectGuid dog) const { return _sic.Active() && _sic.Body() == dog; }

        // From the dog's DamageTaken: noted only (rule 11), handled in his next update.
        void DogRefuses(ObjectGuid dog, ObjectGuid by)
        {
            for (Refusal const& r : _f.refusals)
                if (r.dog == dog)
                    return;

            _f.refusals.push_back({ dog, by });
        }

        // ---- `.dbtest mc golemagg` ----

        bool TestFight() const { return InFight() && _holds; }
        void TestSkip() { _loop.Skip(); }
        void TestSplash() { Splash(); }
        void TestQuake() { Quake(); }
        void TestSic() { StartSic(); }

        void TestHeat(uint32 stacks)
        {
            _loop.SetHeat(stacks);
            ApplyHeat();
            Describe();
        }

        void TestRefuse(std::size_t dog)
        {
            if (dog < _dogs.size())
                DogRefuses(_dogs[dog], ObjectGuid::Empty);
        }

        std::string TestState() const
        {
            return Acore::StringFormat("state={} ms={} heat={} halved={}{} sic={} taut={}{} lit={}{}",
                _loop.Molten() ? "molten" : "crusted", _loop.StateMs(), _loop.Heat(),
                _loop.WasHalved(0) ? 1 : 0, _loop.WasHalved(1) ? 1 : 0, _sic.Active() ? 1 : 0,
                _chains[0].taut ? 1 : 0, _chains[1].taut ? 1 : 0,
                _chains[0].line.Lit() ? 1 : 0, _chains[1].line.Lit() ? 1 : 0);
        }

        // ---- the frame's hooks ----

        void OnReset() override
        {
            _f = Fight();
            _arena.Reset();
            CleanBody();
            KeepTrust();
        }

        void OnPull(Unit* /*who*/) override
        {
            _f = Fight();
            _loop.Start(Heroic());
            _holds = true;

            BossMechanics::EncounterOptions options;
            options.bossStateId = kSlot;
            Mechanic::BeginEncounter(me, options);

            // "Rooted in the middle": his tank comes to him, and nothing pulls him off the place the chains start from.
            me->SetControlled(true, UNIT_STATE_ROOT);
            KeepTrust();
            DoCastSelf(SPELL_MOLTEN, true);

            FindDogs();
            for (std::size_t i = 0; i < _dogs.size(); ++i)
                if (Creature* dog = Dog(i))
                {
                    if (!dog->IsInCombat())
                        DoZoneInCombat(dog, kRagerZoneYd);

                    Mechanic::TrackUnit(me, dog);
                    ApplyAddHealth(dog, RagerHealth(Heroic(), Clamped()));
                    StartChain(i, dog);
                }

            _f.pyroMs = urand(3000, Tune::kPyroEveryMs);
            RenewHold();
            Describe();
            _arena.Engage(me);
        }

        void OnFightEnd(DungeonKit::Raid::FightEnd /*why*/) override
        {
            _holds = false;
            _sic.Stop(me);
            for (Chain& chain : _chains)
            {
                chain.line.Stop(me);
                chain.look.Drop(me);
            }

            for (MechanicHandle const& hold : _f.holds)
                Mechanic::Cancel(me, hold);
            Mechanic::Cancel(me, _f.meleeSpots);

            LogSummary(me, kKey, Counters());
            me->SetControlled(false, UNIT_STATE_ROOT);
            CleanBody();
            // The dogs go home with him; on the kill the instance script puts them down (his slot turns DONE).
            if (me->IsAlive())
                for (std::size_t i = 0; i < _dogs.size(); ++i)
                    if (Creature* dog = Dog(i))
                        if (dog->IsInCombat())
                            dog->AI()->EnterEvadeMode(EVADE_REASON_OTHER);

            _arena.Reset();
            _f = Fight();
            _loop.Start(false);
            _dogs = {};
        }

        void OnKill(Unit* /*killer*/) override
        {
            AddLoot(BossListRef(kSlot, Heroic()));
        }

        std::string KillDetail() const override { return Counters(); }

        bool ZoneSummon(Creature* summon) const override
        {
            return summon && summon->GetEntry() != MoltenCoreKit::NPC_KIT_STALKER;
        }

        void FightAuras(std::vector<uint32>& spells) const override
        {
            spells.push_back(SPELL_SIC_MARK);
            spells.push_back(SPELL_MANGLE);
        }

        // ---- the brands ----

        bool BrandBusy(uint32 /*brand*/) const override
        {
            return _loop.Molten() && MoltenCoreKit::InWindows(MoltenCoreKit::kBusyGolemagg, _loop.StateMs());
        }

        std::vector<Creature*> FightEnemies() override
        {
            std::vector<Creature*> out{ me };
            for (std::size_t i = 0; i < _dogs.size(); ++i)
                if (Creature* dog = Dog(i))
                    out.push_back(dog);

            return out;
        }

        std::vector<uint32> MarkAuras() const override { return { SPELL_SIC_MARK }; }

        // ---- the fight ----

        void UpdateFight(uint32 diff) override
        {
            if (!_arena.Update(me, diff))
                return;     // evading

            if (!TakeWounds())
                return;     // the last one killed him

            HitTank();
            _sic.Update(me, diff);
            Bite();
            for (std::size_t i = 0; i < _chains.size(); ++i)
                UpdateChain(i, diff);

            SlagStep const step = _loop.Update(diff);
            if (step.hardened)
                Harden();

            if (step.cooled)
                Ignite(false);

            if (step.splash)
                Splash();

            if (step.sic)
                StartSic();

            if (step.quake)
                Quake();

            _f.holdMs += diff;
            if (_f.holdMs >= Tune::kHoldRenewMs)
                RenewHold();

            _f.meleeMs += diff;
            if (_f.meleeYd > 0.f && _f.meleeMs >= Tune::kMeleeSpotRenewMs)
                PlaceMelee();

            if (_f.pyroMs <= diff)
            {
                Pyroblast();
                _f.pyroMs = Tune::kPyroEveryMs;
            }
            else
                _f.pyroMs -= diff;

            DoMeleeAttackIfReady();
        }

    private:
        struct Refusal
        {
            ObjectGuid dog;
            ObjectGuid by;
        };

        struct Chain
        {
            DungeonKit::LiveChain line;
            MoltenCoreKit::ChainLook look;
            bool taut = false;                  // past the Trust: it warns, then burns
        };

        struct Fight
        {
            std::vector<Refusal> refusals;
            std::vector<MechanicHandle> holds;
            MechanicHandle quake;
            MechanicHandle meleeSpots;          // bots: where the melee wait, outside the Earthquake
            std::unordered_map<ObjectGuid, Position> meleeAt;
            float meleeYd = 0.f;                // 0: they do not wait
            uint32 meleeMs = 0;
            float tankQuakeYd = 0.f;            // an Earthquake landed: his tank's share is due
            uint32 pyroMs = 0;
            uint32 holdMs = 0;
            uint32 sics = 0;
            bool bitten = false;
            // counters
            uint32 pyros = 0;
            uint32 splashes = 0;
            uint32 quakes = 0;
            uint32 wounds = 0;
            uint32 cracks = 0;
            uint32 cooled = 0;
            uint32 caught = 0;
            uint32 crossed = 0;
            uint32 maxHeat = 0;
        };

        void Fire(char const* mechanic, std::string const& detail = {}) const
        {
            LogFiring(me, kKey, mechanic, FightMs(), detail);
        }

        std::string Counters() const
        {
            return Acore::StringFormat("cracks={} cooled={} wounds={} sics={} caught={} crossed={} splashes={} "
                "quakes={} pyros={} maxheat={}", _f.cracks, _f.cooled, _f.wounds, _f.sics, _f.caught, _f.crossed,
                _f.splashes, _f.quakes, _f.pyros, _f.maxHeat);
        }

        // The brand of Koro Inspires him near a standard, and a percent hit does not read the aura (rule 3).
        float Scaled(float pct) const
        {
            return me->HasAura(MoltenCoreKit::SPELL_BRAND_INSPIRE) ? pct * (1.f + Tune::kInspiredPct / 100.f) : pct;
        }

        // His spawn has a creature_addon row, which hides the template's: the script gives him the Trust, as stock.
        void KeepTrust()
        {
            if (!me->HasAura(SPELL_TRUST_AURA))
                DoCastSelf(SPELL_TRUST_AURA, true);
        }

        void CleanBody()
        {
            for (uint32 spell : { SPELL_MOLTEN, SPELL_CRUSTED, SPELL_OVERHEATED })
                me->RemoveAurasDueToSpell(spell);
        }

        // ---- the dogs ----

        void FindDogs()
        {
            std::list<Creature*> found;
            me->GetCreatureListWithEntryInGrid(found, NPC_CORE_RAGER, kRagerSearchYd);
            found.remove_if([](Creature const* dog) { return !dog->IsAlive(); });
            found.sort([](Creature const* a, Creature const* b) { return a->GetGUID() < b->GetGUID(); });
            _dogs = {};
            std::size_t i = 0;
            for (Creature* dog : found)
                if (i < _dogs.size())
                    _dogs[i++] = dog->GetGUID();
        }

        // Living only.
        Creature* Dog(std::size_t i) const
        {
            Creature* dog = i < _dogs.size() && _dogs[i] ? ObjectAccessor::GetCreature(*me, _dogs[i]) : nullptr;
            return dog && dog->IsAlive() ? dog : nullptr;
        }

        std::size_t IndexOf(ObjectGuid dog) const
        {
            return static_cast<std::size_t>(std::find(_dogs.begin(), _dogs.end(), dog) - _dogs.begin());
        }

        // N5, N6: each dog that was brought to half stands up whole, and he takes 2% of his health for it
        // (heroic 1.25%), exactly and with no threat to the player. False: he died of it.
        bool TakeWounds()
        {
            std::vector<Refusal> refusals;
            refusals.swap(_f.refusals);
            for (Refusal const& r : refusals)
            {
                Creature* dog = ObjectAccessor::GetCreature(*me, r.dog);
                if (!dog || !dog->IsAlive())
                    continue;

                dog->CastSpell(dog, SPELL_FULL_HEAL, true);
                dog->SetFullHealth();
                dog->CastSpell(dog, SPELL_REFUSE_LOOK, true);
                dog->AI()->Talk(EMOTE_RAGER_REFUSE);
                DoCastSelf(SPELL_WOUND_LOOK, true);

                std::size_t const index = IndexOf(r.dog);
                uint32 const wound = WoundOf(me->GetMaxHealth(), Heroic());
                Player* by = ObjectAccessor::GetPlayer(*me, r.by);
                ++_f.wounds;
                Fire("refuse", Acore::StringFormat("dog={} by={} wound={} state={}", index, by ? by->GetName() : "-",
                    wound, _loop.Molten() ? "molten" : "crusted"));

                // The wound is the raid's damage: it counts for the kill's loot.
                me->LowerPlayerDamageReq(std::min(wound, me->GetHealth()), true, by ? by->GetLevel() : 0);
                if (me->GetHealth() <= wound)
                {
                    Unit::Kill(by ? static_cast<Unit*>(by) : me->GetVictim(), me);
                    return false;
                }

                me->SetHealth(me->GetHealth() - wound);
                if (_loop.Halved(index))
                    Ignite(true);
                else
                    Describe();     // the bots go to the other dog
            }

            return true;
        }

        // ---- the states ----

        void Harden()
        {
            me->RemoveAurasDueToSpell(SPELL_MOLTEN);
            DoCastSelf(SPELL_CRUSTED, true);
            Talk(EMOTE_CRUSTED);
            Fire("crusted", Acore::StringFormat("heat={} bots={}", _loop.Heat(), BotsCrack(Heroic(), _loop.Heat())
                ? "crack" : "cool"));
            Describe();
        }

        // Molten again: `cracked` by the dogs, else the Crusted ran its full time and cooled him.
        void Ignite(bool cracked)
        {
            me->RemoveAurasDueToSpell(SPELL_CRUSTED);
            DoCastSelf(SPELL_MOLTEN, true);
            if (cracked)
            {
                ++_f.cracks;
                // The one still being called falls away with the crust.
                Mechanic::Cancel(me, _f.quake);
                _f.quake = {};
                DoCastSelf(SPELL_CRACK_LOOK, true);
                Talk(EMOTE_CRACK);
                if (Heroic())
                    Talk(EMOTE_OVERHEATED);
            }
            else
                ++_f.cooled;

            Talk(EMOTE_MOLTEN);
            ApplyHeat();
            Fire("molten", Acore::StringFormat("cracked={} heat={}{}", cracked ? 1 : 0, _loop.Heat(),
                _loop.Heat() >= Tune::kHeatCeiling ? " ceiling=1" : ""));
            Describe();
        }

        void ApplyHeat()
        {
            uint32 const heat = _loop.Heat();
            _f.maxHeat = std::max(_f.maxHeat, heat);
            if (!heat)
            {
                me->RemoveAurasDueToSpell(SPELL_OVERHEATED);
                return;
            }

            int32 const delta = int32(heat) - int32(me->GetAuraCount(SPELL_OVERHEATED));
            if (delta)
                MoltenCoreKit::AddTaken(me, SPELL_OVERHEATED, delta, kKey, Tune::kHeatCeiling);
        }

        // ---- the casts ----

        void Pyroblast()
        {
            std::vector<Player*> const players = RandomPlayers(me, kSlot, Targets(Tune::kPyroPer));
            for (Player* player : players)
                DoCast(player, SPELL_PYROBLAST, true);

            _f.pyros += uint32(players.size());
            Fire("pyroblast", Acore::StringFormat("targets={}", players.size()));
        }

        // N2: 3 yd circles 0 to 5 yd from random players, tanks in the pool.
        void Splash()
        {
            uint32 const count = SplashCount(Targets(Tune::kSplashPer), Targets(Tune::kHeatSplashPer), _loop.Heat());
            std::vector<Player*> const players = RandomPlayers(me, kSlot, count);
            if (players.empty())
                return;

            float const pct = Scaled(Tune::kSplashPct);
            for (uint32 i = 0; i < count; ++i)
            {
                Player const* player = players[i % players.size()];
                float const away = frand(0.f, Tune::kSplashAwayYd);
                float const angle = frand(0.f, 2.f * float(M_PI));
                Position at = player->GetPosition();
                float const x = at.GetPositionX() + std::cos(angle) * away;
                float const y = at.GetPositionY() + std::sin(angle) * away;
                float z = at.GetPositionZ();
                me->UpdateGroundPositionZ(x, y, z);
                if (_room.Contains({ x, y }, z))
                    at.Relocate(x, y, z);

                Mechanic::Circle(me, BossMechanics::Anchor(at), Tune::kSplashRadius, Ms(Tune::kSplashWarnMs))
                    .Damage(pct).TankDamage(pct).School(SPELL_SCHOOL_FIRE)
                    .Spell(SPELL_SPLASH_HIT).Weakened().Tag(TAG_SPLASH);
            }

            _f.splashes += count;
            Fire("splash", Acore::StringFormat("circles={} heat={}", count, _loop.Heat()));
        }

        // N3: everyone but his tank gets out of the ring; the tank stays and is hit all the same.
        void Quake()
        {
            float const radius = QuakeRadius(_loop.Heat());
            BossMechanics::Eligibility others;
            others.roles = BossMechanics::Role::Healer | BossMechanics::Role::Damage;
            MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(me), radius, Ms(Tune::kQuakeWarnMs));
            ref.Damage(Scaled(Tune::kQuakePct)).School(SPELL_SCHOOL_NORMAL).Spell(SPELL_QUAKE_HIT).Eligible(others)
                .ZTolerance(kQuakeZYd).Tag(TAG_QUAKE);
            ref.OnResolve([this, radius](BossMechanics::ResolveResult const& r)
            {
                _f.tankQuakeYd = radius;
                Fire("quake-landed", Acore::StringFormat("hits={}", r.hits.size()));
            });
            _f.quake = ref.Handle();
            ++_f.quakes;
            Fire("quake", Acore::StringFormat("radius={:.0f}", radius));
        }

        // After the ring's own hit: a RegistryHit is never made inside the registry's update.
        void HitTank()
        {
            if (_f.tankQuakeYd <= 0.f)
                return;

            float const radius = _f.tankQuakeYd;
            _f.tankQuakeYd = 0.f;
            DoCastSelf(SPELL_QUAKE_LOOK, true);
            Player* tank = me->GetVictim() ? me->GetVictim()->ToPlayer() : nullptr;
            if (!tank || me->GetExactDist2d(tank) > radius)
                return;

            DungeonKit::RegistryHitSpec hit;
            hit.pct = Scaled(Tune::kQuakePct);
            hit.tankPct = hit.pct;
            hit.school = SPELL_SCHOOL_NORMAL;
            hit.spellId = SPELL_QUAKE_HIT;
            hit.weakened = false;
            hit.tag = TAG_QUAKE_TANK;
            DungeonKit::RegistryHit(me, { tank->GetGUID() }, hit);
        }

        // ---- the chains ----

        void StartChain(std::size_t i, Creature* dog)
        {
            DungeonKit::ChainSpec spec;
            spec.width = Tune::kChainWidth;
            spec.pct = Tune::kChainPct;
            spec.tankPct = Tune::kChainPct;
            spec.school = SPELL_SCHOOL_FIRE;
            spec.spellId = SPELL_CHAIN_HIT;
            spec.weakened = true;
            spec.tag = TAG_CHAIN;
            spec.cold = true;       // until its dog is pulled off him
            spec.onCross = [this, i](Unit* hit)
            {
                ++_f.crossed;
                Fire("chain-cross", Acore::StringFormat("dog={} player={}", i, hit ? hit->GetName() : "-"));
            };
            Chain& chain = _chains[i];
            chain.taut = false;
            if (chain.line.Start(me, dog, me, std::move(spec)))
                chain.look.Show(me, dog, me, false);
        }

        // Slack: the faint iron line, harmless. Taut: it catches fire at once and hurts nobody for `kChainWarnMs`. That
        // is the warning: the faint line was there all along and would tell a player nothing.
        void UpdateChain(std::size_t i, uint32 diff)
        {
            Chain& chain = _chains[i];
            Creature* dog = Dog(i);
            if (!dog)
            {
                chain.line.Stop(me);
                chain.look.Drop(me);
                return;
            }

            bool const taut = ChainTaut(chain.taut, me->GetExactDist2d(dog));
            if (taut != chain.taut)
            {
                chain.taut = taut;
                chain.line.SetLit(me, taut, Ms(Tune::kChainWarnMs));
                Fire(taut ? "chain-taut" : "chain-slack", Acore::StringFormat("dog={}", i));
            }

            bool const lit = chain.line.Lit();
            chain.line.Update(me, diff);
            if (!lit && chain.line.Lit())
                Fire("chain-lit", Acore::StringFormat("dog={}", i));

            chain.look.Burn(me, chain.line.Lit() || chain.line.Warning());
        }

        // ---- Sic ----

        // N7: the dogs take turns; a random player who tanks nothing, rather 10 yd and more from the dog.
        void StartSic()
        {
            if (_sic.Active())
                return;

            std::size_t const first = _f.sics % 2;
            Creature* dog = Dog(first) ? Dog(first) : Dog(1 - first);
            Player* prey = dog ? PickPrey(dog) : nullptr;
            if (!prey)
            {
                Fire("sic-skipped", dog ? "no-prey" : "no-dog");
                return;
            }

            MoltenCoreKit::RunnerSpec spec;
            spec.chase.speed = Tune::kSicSpeed;
            spec.chase.reach = Tune::kSicReachYd;
            spec.chase.life = Ms(Tune::kSicMs);
            spec.chase.endOnArrive = false;
            spec.chase.pick.minRange = kNoPickYd;       // its prey died: it goes back to its tank
            spec.fleeYd = Tune::kSicFleeYd;
            spec.markAura = SPELL_SIC_MARK;
            spec.tag = TAG_SIC;
            spec.onEnd = [this](Creature* /*chaser*/, DungeonKit::ChaseEnd why) { SicOver(why); };
            if (!_sic.Start(me, dog, prey, std::move(spec)))
            {
                Fire("sic-skipped", "refused");
                return;
            }

            ++_f.sics;
            _f.bitten = false;
            Talk(EMOTE_SIC, prey);
            Fire("sic", Acore::StringFormat("dog={} prey={}", IndexOf(dog->GetGUID()), prey->GetName()));
            RenewHold();
            Describe();
        }

        // Rather one who does not stand beside the dog (PreyOf).
        Player* PickPrey(Creature const* hunter)
        {
            DungeonKit::PickRule rule = RandomPlayerRule(me, kSlot, true);
            for (std::size_t i = 0; i < _dogs.size(); ++i)
                if (Creature* dog = Dog(i))
                    if (Unit* victim = dog->GetVictim())
                        rule.exclude.push_back(victim->GetGUID().GetRawValue());

            // Tanks who hold nothing now, and a brand's carriers: only when nobody else is left.
            std::vector<Player*> const players = DungeonKit::PickPlayers(me, rule, kAllPlayers);
            std::vector<PreyView> views;
            for (Player* player : players)
                views.push_back({ hunter->GetExactDist2d(player), player->HasTankSpec() || HasBrandJob(player) });
            if (std::optional<std::size_t> const prey = PreyOf(views, urand(0, 1000)))
                return players[*prey];

            return nullptr;
        }

        // It reached its prey: one Mangle a hunt.
        void Bite()
        {
            if (!_sic.Active() || _f.bitten || _sic.Chase().AliveMs() < Tune::kSicGraceMs)
                return;

            Creature* dog = ObjectAccessor::GetCreature(*me, _sic.Body());
            Player* prey = ObjectAccessor::GetPlayer(*me, _sic.Target());
            if (!dog || !dog->IsAlive() || !prey || !prey->IsAlive() || _sic.Chase().Holding()
                || dog->GetExactDist2d(prey) > Tune::kSicReachYd)
                return;

            _f.bitten = true;
            ++_f.caught;
            dog->CastSpell(prey, SPELL_MANGLE, true);
            Fire("sic-caught", Acore::StringFormat("prey={}", prey->GetName()));
        }

        void SicOver(DungeonKit::ChaseEnd why)
        {
            Fire("sic-over", Acore::StringFormat("why={} caught={}", uint32(why), _f.bitten ? 1 : 0));
            if (_holds)
            {
                RenewHold();
                Describe();
            }
        }

        // ---- the bots ----

        // Both dogs on one spot, but for one that hunts: the bot a dog is on takes the task whatever its role, so its
        // prey would be told to park it. The tank role only keeps the spot from being ground that the others leave.
        void RenewHold()
        {
            for (MechanicHandle const& hold : _f.holds)
                Mechanic::Cancel(me, hold);

            _f.holds.clear();
            _f.holdMs = 0;
            Vec2 const spot = HoldSpot({ me->GetPositionX(), me->GetPositionY() });
            float const z = FloorZ(spot);
            BossMechanics::Eligibility tanks;
            tanks.roles = BossMechanics::Role::Tank;
            for (std::size_t i = 0; i < _dogs.size(); ++i)
                if (Creature* dog = Dog(i); dog && !Hunts(dog->GetGUID()))
                {
                    MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(Position(spot.x, spot.y, z, 0.f)),
                        Tune::kHoldRadius, Ms(Tune::kHoldMs));
                    ref.Park(dog).NoTelegraph().Eligible(tanks).Within(FloorBounds(kSlot)).Tag(TAG_DOG_HOLD);
                    _f.holds.push_back(ref.Handle());
                }
        }

        // Him while he is Molten; in a Crusted the dog not yet at half, one after the other, unless they let him cool.
        // The off tank has the dogs all fight, but for one that hunts (it ignores taunts): that one is no healer's and,
        // beside another tank, not the main tank's. A bot ranks what is on a non-tank above all else otherwise.
        void Describe()
        {
            BossMechanics::Descriptor d;
            d.targets.emplace_back(uint32(NPC_CORE_RAGER), int8(2), BossMechanics::Who::AssistTank);
            if (_sic.Active())
            {
                std::vector<BossMechanics::Who> leave{ BossMechanics::Who::AssistTank, BossMechanics::Who::Healer };
                if (MainTankLeavesHunter(LivingTanks()))
                    leave.push_back(BossMechanics::Who::MainTank);
                for (BossMechanics::Who const who : leave)
                    d.ignores.push_back(BossMechanics::IgnoreEntry::ForUnit(_sic.Body().GetRawValue()).For(who));
            }

            bool const crack = !_loop.Molten() && BotsCrack(Heroic(), _loop.Heat());
            bool picked = false;
            for (std::size_t i = 0; i < _dogs.size(); ++i)
            {
                if (!_dogs[i])
                    continue;

                if (crack && !picked && !_loop.WasHalved(i) && Dog(i))
                {
                    picked = true;
                    d.targets.push_back(BossMechanics::TargetEntry::ForUnit(_dogs[i].GetRawValue(), 3,
                        BossMechanics::Who::Dps));
                }
                else
                    d.ignores.push_back(BossMechanics::IgnoreEntry::ForUnit(_dogs[i].GetRawValue())
                        .For(BossMechanics::Who::Dps));
            }

            d.phase = _loop.Molten() ? 1 : crack ? 2 : 3;
            Mechanic::Describe(me, std::move(d));
            KeepMeleeOut(MeleeWaitYd(Heroic(), _loop.Molten(), _loop.Heat()));
        }

        std::size_t LivingTanks() const
        {
            std::size_t tanks = 0;
            for (MapReference const& ref : me->GetMap()->GetPlayers())
                if (Player* player = ref.GetSource())
                    tanks += player->IsAlive() && !player->IsGameMaster() && player->HasTankSpec();

            return tanks;
        }

        // The melee bots' places outside `yd` round him in a Crusted that nobody cracks; 0: none. A place of its own
        // for each, never ground to keep off: a lasting ring round him sends tanks off to drag him and the dogs out.
        void KeepMeleeOut(float yd)
        {
            if (yd == _f.meleeYd)
                return;

            _f.meleeYd = yd;
            _f.meleeAt.clear();
            PlaceMelee();
            if (yd > 0.f)
                Fire("melee-wait", Acore::StringFormat("yards={:.0f} bots={}", yd, _f.meleeAt.size()));
        }

        // Called anew before it falls due, so they stay. Whoever has a place keeps it.
        void PlaceMelee()
        {
            Mechanic::Cancel(me, _f.meleeSpots);
            _f.meleeSpots = {};
            _f.meleeMs = 0;
            if (_f.meleeYd <= 0.f)
                return;

            BossMechanics::RoleProvider const& roles = BossMechanics::GetRoleProvider();
            std::unordered_map<ObjectGuid, Position> spots;
            for (MapReference const& ref : me->GetMap()->GetPlayers())
            {
                // Only the one who has him is a tank to the role provider: the dogs' tank is told by his spec.
                Player* p = ref.GetSource();
                if (!p || !p->IsAlive() || !IsBotPlayer(p) || p->HasTankSpec() || HasBrandJob(p)
                    || roles.Get(me, p) != BossMechanics::Role::Damage || !BossMechanics::IsMeleeDamageDealer(p))
                    continue;

                auto const had = _f.meleeAt.find(p->GetGUID());
                std::optional<Position> const at = had != _f.meleeAt.end() ? had->second : MeleePlace(p);
                if (at)
                    spots.emplace(p->GetGUID(), *at);
            }
            _f.meleeAt = spots;
            if (!spots.empty())
                _f.meleeSpots = Mechanic::Spot(me, spots, Ms(Tune::kMeleeSpotMs), Tune::kMeleeSpotYd).NoTelegraph()
                    .Within(FloorBounds(kSlot)).Handle();
        }

        // His floor at `at`, up to 33 yd off. His room climbs by up to 9 yd over that way, and the map's height is
        // searched downward from 2 yd over the one it is given.
        float FloorZ(Vec2 at) const
        {
            float const z = me->GetMapHeight(at.x, at.y, me->GetPositionZ() + Tune::kGroundUpYd);
            return z > INVALID_HEIGHT ? z : me->GetPositionZ();
        }

        std::optional<Position> MeleePlace(Player* p) const
        {
            Vec2 const him = DungeonKit::PlaneOf(me);
            float const yd = _f.meleeYd + Tune::kMeleeSpotYd;
            for (float const bearing : MeleeWaitBearings(DungeonKit::BearingTo(him, DungeonKit::PlaneOf(p)),
                DungeonKit::BearingTo(him, HoldSpot(him))))
            {
                Vec2 const at = DungeonKit::Advance(him, bearing, yd);
                float const z = FloorZ(at);
                std::optional<Position> const dry = Mechanic::DryFloorNear(p, Position(at.x, at.y, z, 0.f), 2.f, 0.f);
                if (dry && _room.Contains({ dry->GetPositionX(), dry->GetPositionY() }, dry->GetPositionZ()))
                    return dry;
            }
            return std::nullopt;
        }

        static bool HasBrandJob(Player const* p)
        {
            return p->HasAura(MoltenCoreKit::SPELL_BRAND_BOMB) || p->HasAura(MoltenCoreKit::SPELL_BRAND_CHAIN_BOND)
                || p->HasAura(MoltenCoreKit::SPELL_BRAND_FIRESWORN_MARK);
        }

        Fight _f;
        SlagLoop _loop;
        Arena _room;
        DungeonKit::ArenaGuard _arena;
        std::array<ObjectGuid, 2> _dogs;
        std::array<Chain, 2> _chains;
        MoltenCoreKit::FixatedRunner _sic;
        bool _holds = false;
    };

    struct npc_core_rager_rework : public ScriptedAI
    {
        explicit npc_core_rager_rework(Creature* creature) : ScriptedAI(creature),
            _instance(creature->GetInstanceScript()) { }

        void Reset() override
        {
            _mangleMs = Tune::kMangleFirstMs;
            _leashMs = 0;
            if (_instance && _instance->GetBossState(kSlot) == DONE)
                DoCastSelf(SPELL_CORE_RAGER_QUIET_SUICIDE, true);
        }

        void JustEngagedWith(Unit* who) override
        {
            ScriptedAI::JustEngagedWith(who);
            DungeonKit::LinkPull(Golemagg(), who);
        }

        // It leaves the fight with him, never alone.
        void EnterEvadeMode(EvadeReason why) override
        {
            boss_golemagg_rework const* boss = Boss();
            if (boss && boss->HoldsDogs() && me->IsAlive())
            {
                DoZoneInCombat(nullptr, kRagerZoneYd);
                return;
            }

            ScriptedAI::EnterEvadeMode(why);
        }

        void DamageTaken(Unit* attacker, uint32& damage, DamageEffectType type, SpellSchoolMask mask) override
        {
            ScriptedAI::DamageTaken(attacker, damage, type, mask);
            boss_golemagg_rework* boss = Boss();
            if (!boss || !boss->HoldsDogs() || !me->HealthBelowPctDamaged(Tune::kRefusePct, damage))
                return;

            damage = 0;
            Player const* by = attacker ? attacker->GetCharmerOrOwnerPlayerOrPlayerItself() : nullptr;
            boss->DogRefuses(me->GetGUID(), by ? by->GetGUID() : ObjectGuid::Empty);
        }

        void UpdateAI(uint32 diff) override
        {
            NoAssist(me);
            if (!UpdateVictim())
                return;

            _leashMs += diff;
            if (_leashMs >= 1000)
            {
                _leashMs = 0;
                Creature const* golemagg = Golemagg();
                if (golemagg && me->GetDistance(golemagg) > Tune::kLeashYd)
                {
                    DungeonKit::LogMechanic(kLogDungeon, kKey, "leash", "a dog left him");
                    _instance->DoAction(ACTION_RESET_GOLEMAGG_ENCOUNTER);
                    return;
                }
            }

            boss_golemagg_rework const* boss = Boss();
            if ((boss && boss->Hunts(me->GetGUID())) || me->HasUnitState(UNIT_STATE_CASTING))
                return;

            if (_mangleMs <= diff)
            {
                DoCastVictim(SPELL_MANGLE);
                _mangleMs = Tune::kMangleEveryMs;
            }
            else
                _mangleMs -= diff;

            DoMeleeAttackIfReady();
        }

    private:
        Creature* Golemagg() const
        {
            return _instance ? _instance->GetCreature(kSlot) : nullptr;
        }

        boss_golemagg_rework* Boss() const
        {
            Creature* golemagg = Golemagg();
            return golemagg ? dynamic_cast<boss_golemagg_rework*>(golemagg->AI()) : nullptr;
        }

        InstanceScript* _instance;
        uint32 _mangleMs = Tune::kMangleFirstMs;
        uint32 _leashMs = 0;
    };

    // ---- .dbtest mc golemagg ----

    boss_golemagg_rework* Fighting(ChatHandler* handler)
    {
        Creature* boss = McTest::FindBoss(handler, NPC_GOLEMAGG);
        if (!boss)
            return nullptr;

        boss_golemagg_rework* ai = dynamic_cast<boss_golemagg_rework*>(boss->AI());
        if (!ai || !ai->TestFight())
        {
            handler->SendErrorMessage("{}", ai ? "Golemagg is not in a fight."
                : "Golemagg is not running boss_golemagg_rework (check the ScriptName).");
            return nullptr;
        }

        return ai;
    }

    template <void (boss_golemagg_rework::*Call)()>
    bool HandleCall(ChatHandler* handler)
    {
        boss_golemagg_rework* ai = Fighting(handler);
        if (!ai)
            return false;

        (ai->*Call)();
        handler->PSendSysMessage("{}", ai->TestState());
        return true;
    }

    bool HandleRefuse(ChatHandler* handler, Optional<uint32> dog)
    {
        boss_golemagg_rework* ai = Fighting(handler);
        if (!ai)
            return false;

        ai->TestRefuse(dog.value_or(0));
        handler->PSendSysMessage("{}", ai->TestState());
        return true;
    }

    bool HandleBoth(ChatHandler* handler)
    {
        boss_golemagg_rework* ai = Fighting(handler);
        if (!ai)
            return false;

        ai->TestRefuse(0);
        ai->TestRefuse(1);
        handler->PSendSysMessage("{}", ai->TestState());
        return true;
    }

    bool HandleStacks(ChatHandler* handler, uint32 stacks)
    {
        boss_golemagg_rework* ai = Fighting(handler);
        if (!ai)
            return false;

        ai->TestHeat(stacks);
        handler->PSendSysMessage("{}", ai->TestState());
        return true;
    }

    bool HandleLoop(ChatHandler* handler)
    {
        boss_golemagg_rework const* ai = Fighting(handler);
        if (!ai)
            return false;

        handler->PSendSysMessage("{}", ai->TestState());
        return true;
    }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "", McTest::BossRun<kSlot>, SEC_GAMEMASTER, Console::No },
            { "info", McTest::BossInfo<kSlot>, SEC_GAMEMASTER, Console::No },
            { "loop", HandleLoop, SEC_GAMEMASTER, Console::No },
            { "next", HandleCall<&boss_golemagg_rework::TestSkip>, SEC_GAMEMASTER, Console::No },
            { "splash", HandleCall<&boss_golemagg_rework::TestSplash>, SEC_GAMEMASTER, Console::No },
            { "quake", HandleCall<&boss_golemagg_rework::TestQuake>, SEC_GAMEMASTER, Console::No },
            { "sic", HandleCall<&boss_golemagg_rework::TestSic>, SEC_GAMEMASTER, Console::No },
            { "refuse", HandleRefuse, SEC_GAMEMASTER, Console::No },
            { "crack", HandleBoth, SEC_GAMEMASTER, Console::No },
            { "overheat", HandleStacks, SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_golemagg_rework()
{
    RegisterDungeonReworkCreatureAI(boss_golemagg_rework, kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_core_rager_rework, kInstanceScriptName);
    McTest::RegisterBoss(kBossKeys[kSlot], TestCommands());
}
