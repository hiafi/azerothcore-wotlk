/*
 * mod-dungeon-bosses, Sunken Temple: the dungeon's own kit (KT-ST; handoff sections 3.4 and 3.11 P10, rules 2, 6, 8,
 * 16, 17, 18, 156). P10, one Defender signature in three places: the six statue Defenders (D8), the six pit Defenders
 * of The Wardens Return (D7H, the heroic values) and Atal'alarion's taken powers (D7H, his cadence). The pure half
 * (powers, values, presets, rules) is SunkenTempleKitLogic.h. P13 (two worlds) is the shared kit's:
 * DungeonKit::HitBothWorlds, SideOf / IsPresent / CountSides (src/Kit/DungeonKitDream.h) and DreamStandIns
 * (src/Kit/DungeonKitDreamWake.h). Owned by KT-ST until it reports, then by the orchestrator (a WP asks for a change
 * in its report). Never write a local copy of these.
 *
 * The six signatures, each (owner, values) (the values carry the caller's spell and entry ids):
 *
 *   RendingStrike     Gasher: the Strike on the owner's victim and one more bleed stack on it (returns the stacks);
 *                     ClearRending takes every bleed of this owner off every player (his death; Atal'alarion's bind)
 *   Frailty           Zul'Lor: the bar landed: the debuff on every present player within radiusYd (returns how many);
 *                     the bar itself is FrailtyBar(values) on the caller's DungeonKit::BarLatch (or the driver's)
 *   ForkedLightning   Zolo: a random present player (or `first`) and the fork chain (ForkChain), one registry hit
 *                     (RegistryHit, IGNORE_CASTER_MODIFIERS flat, no Weakened: unavoidable, the Spread is the answer);
 *                     returns the players hit. RaiseForkSpread: the bots' persistent no-damage Spread of forkYd
 *   ShieldWallDamage  Loro: from DamageTaken, a hit from the front arc deals reducePct less (ShieldWallScaled);
 *                     RaiseShieldWall: the look aura and the bots' rule (a persistent no-damage Cone on his front,
 *                     TankExempt, FollowFacing: Mol'dar's Door); LowerShieldWall ends both
 *   Volley            Hukku: the bar landed: one registry hit on every present player within rangeYd (RegistryHit,
 *                     flat, no Weakened: the kick is the answer); the bar is VolleyBar(values), kickable
 *   HealingWard       Mijan: a ward beside the owner (passive, rooted, its health set, life or until killed), a kill
 *                     target for the bots; WardHeal is one tick (the owner healed healPct of his maximum)
 *
 * The bots' entries (DescribePower): Frailty a DispelEntry (debuffSpell), the Volley an InterruptEntry (the owner's
 * entry, castSpell), the ward a TargetEntry (wardEntry, Who::Dps). Shield Wall and the fork Spread are registry
 * shapes (Raise*).
 *
 * DefenderPowers, the driver a Defender or Atal'alarion holds (one per owner, never copied while armed):
 *
 *     SunkenTempleKit::DefenderPowers _powers;             // a statue Defender (D8)
 *     void JustEngagedWith(Unit*) override
 *     {
 *         SunkenTempleKit::DefenderKit kit = SunkenTempleKit::StatueDefenderKit(_heroic);
 *         kit.volley.castSpell = SPELL_HUKKU_VOLLEY_BAR; ...                         // the slice's ids
 *         _powers.Arm(me, kit, SunkenTempleKit::PowerBit(SunkenTempleKit::DefenderPower::Volley), "hukku");
 *     }
 *     void UpdateAI(uint32 diff) override { ...; _powers.Update(me, diff); if (_powers.Busy(me)) return; ... }
 *     void OnSpellCast(SpellInfo const* s) override { BossAI::OnSpellCast(s); _powers.OnSpellCast(me, s); }
 *     void OnSpellFailed(SpellInfo const* s) override { BossAI::OnSpellFailed(s); _powers.OnSpellFailed(me, s); }
 *     void DamageTaken(Unit* a, uint32& damage, DamageEffectType, SpellSchoolMask) override
 *     { _powers.DamageTaken(me, a, damage); }
 *     Reset / EnterEvadeMode / JustDied: _powers.Stop(me, "<why>");    // rule 6: wards, bleeds, debuffs, shapes go
 *
 *     Atal'alarion (D7H): Arm(me, TakenDefenderKit() with D7H's ids, 0, "atalalarion"), then at each chain
 *     Take(me, power, MsToCycleOffset(cycleNow, kTakenCycleOffsetMs[i], kTakenCycleMs)); at each bind
 *     ClearBleed(me).
 *
 * Arm and Take append the held powers' bot entries with Mechanic::EditDescriptor: a boss that calls Mechanic::Describe
 * (replace) after them puts DescribePowers(d) in its own descriptor. Lambdas capture guids only.
 */

#ifndef MOD_DUNGEON_BOSSES_SUNKEN_TEMPLE_KIT_H
#define MOD_DUNGEON_BOSSES_SUNKEN_TEMPLE_KIT_H

#include "BossMechanics.h"
#include "Define.h"
#include "DungeonKitBarLatch.h"
#include "ObjectGuid.h"
#include "SunkenTempleKitLogic.h"
#include <array>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <utility>

class Creature;
class Player;
class SpellInfo;
class Unit;

namespace SunkenTempleKit
{
    // ----------------------------------------------------------------------------------------------------------------
    // The six signatures, each (owner, values)
    // ----------------------------------------------------------------------------------------------------------------

    // Gasher. The Strike (strikeSpell, triggered) on the owner's victim (or `victim`), then one bleed stack from the
    // owner (DungeonKit::AddStacks, cap maxStacks; 0 none). Returns the victim's stacks (0: no victim, no bleed spell).
    uint32 RendingStrike(Creature* owner, RendingValues const& values, Unit* victim = nullptr);
    // Every bleed stack this owner put on any unit of its map goes. Returns how many units lost one.
    uint32 ClearRending(Creature* owner, RendingValues const& values);

    // Zul'Lor. The landed bar: debuffSpell from the owner on every present player within radiusYd. Returns the count.
    uint32 Frailty(Creature* owner, FrailtyValues const& values);
    // The bar for the caller's latch: castSpell, not kickable (the dispel is the answer).
    DungeonKit::BarSpec FrailtyBar(FrailtyValues const& values, uint32 tag = 0);
    // Every Frailty this owner put on the map goes (the end paths). Returns the count.
    uint32 ClearFrailty(Creature* owner, FrailtyValues const& values);

    // Zolo. `first` (null: a random present player within 100 yd of the owner), the fork chain, one registry hit.
    // The bolt's look (spell) is cast at the first, triggered. Returns the players hit (empty: nobody).
    GuidSet ForkedLightning(Creature* owner, ForkValues const& values, Player* first = nullptr);
    // The bots' persistent no-damage Spread of forkYd on every present player (the fight long; Cancel it at the end).
    // `bounds` (rule 12; the caller's FloorBounds): the bots' spread spots stay inside it. Null: none.
    BossMechanics::MechanicHandle RaiseForkSpread(Creature* owner, ForkValues const& values,
        BossMechanics::SpotBounds const* bounds = nullptr);

    // Loro. From the owner's DamageTaken: a hit whose attacker stands in the owner's front arc (isInFront, arcDeg)
    // deals reducePct less. A hit with no attacker, or by the owner itself, is unchanged.
    void ShieldWallDamage(Creature* owner, Unit* attacker, uint32& damage, ShieldWallValues const& values);
    // The look aura on the owner and the bots' judge: a persistent Cone of arcDeg and judgeRadiusYd on the owner's
    // front, TankExempt, FollowFacing, NoTelegraph, no damage (Mol'dar's Door shape), kept inside `bounds` (rule 12;
    // null: none). Returns the judge.
    BossMechanics::MechanicHandle RaiseShieldWall(Creature* owner, ShieldWallValues const& values,
        BossMechanics::SpotBounds const* bounds = nullptr);
    // The judge cancelled (the handle reset) and the look aura removed.
    void LowerShieldWall(Creature* owner, BossMechanics::MechanicHandle& judge, ShieldWallValues const& values);

    // Hukku. The landed bar: one registry hit on every present player within rangeYd. Returns the mechanic.
    BossMechanics::MechanicHandle Volley(Creature* owner, VolleyValues const& values);
    // The bar for the caller's latch: castSpell, kickable (the kick is the reward: no retry).
    DungeonKit::BarSpec VolleyBar(VolleyValues const& values, uint32 tag = 0);

    // Mijan. A ward of wardEntry beside the owner (spawnYd, the owner's phase), passive and rooted, its health
    // wardHealth (0: the template's), despawned after lifeMs (0: until killed). Null: refused or the summon failed.
    Creature* HealingWard(Creature* owner, WardValues const& values);
    // One ward tick: the owner healed WardHealAmount(max, healPct) (healSpell from the ward with that amount, else a
    // plain heal). Returns the amount (0: a dead ward or owner, nothing to heal).
    uint32 WardHeal(Creature* owner, Creature* ward, WardValues const& values);

    // The bots' entries of one power (nothing for Rending, Fork and Shield Wall: shapes or tank healing). `caster` is
    // the bar's caster entry (the owner's).
    void DescribePower(BossMechanics::Descriptor& d, DefenderPower power, DefenderKit const& kit, uint32 casterEntry);

    // ----------------------------------------------------------------------------------------------------------------
    // DefenderPowers: the driver
    // ----------------------------------------------------------------------------------------------------------------

    // Counters for the fight's one-line summary (rule 156).
    struct DefenderCounters
    {
        std::array<uint32, kDefenderPowerCount> fired{};    // per power (a bar counts when it landed)
        uint32 kicks = 0;                                   // Volley bars kicked or interrupted
        uint32 wardsUp = 0;                                 // wards summoned
        uint32 wardHeal = 0;                                // health the wards gave
        uint32 forkHits = 0;                                // players hit by Forked Lightning
        uint32 maxBleed = 0;                                // the most bleed stacks seen
    };

    class DefenderPowers
    {
    public:
        static uint32 constexpr kPollMs = 250;
        static uint32 constexpr kRetryMs = 1000;            // a due power that could not fire (busy, no target)

        // At the pull: the values, and the powers held from the start (PowerBit mask; 0: none, Take adds them).
        // `who` names the owner in the log ("hukku", "atalalarion"); `dungeon` the log's dungeon key (S0's
        // kLogDungeon by default). The bar latch logs under both.
        void Arm(Creature* owner, DefenderKit const& kit, uint8 powers, char const* who,
            char const* dungeon = SunkenTempleRework::kLogDungeon);
        // The owner takes a power now (Atal'alarion at a chain): its clock armed (firstMs: the values', or the given),
        // its shapes raised, its bot entries appended. A held power: nothing (false).
        bool Take(Creature* owner, DefenderPower power, std::optional<uint32> firstMs = std::nullopt);
        bool Holds(DefenderPower power) const { return _held & PowerBit(power); }
        uint8 Held() const { return _held; }

        // The clocks, the bar latch's check, the wards' ticks. Call every UpdateAI while fighting.
        void Update(Creature* owner, uint32 diff);
        // The gate for the owner's other casts and melee (the latch's: casting, or a power's bar running).
        bool Busy(Creature const* owner) const { return _bars.Busy(owner); }
        // From the AI's hooks (after the base): a power's bar landed or failed.
        void OnSpellCast(Creature* owner, SpellInfo const* spell);
        void OnSpellFailed(Creature* owner, SpellInfo const* spell);
        // From DamageTaken (Shield Wall when held).
        void DamageTaken(Creature* owner, Unit* attacker, uint32& damage) const;
        // Atal'alarion's bind: the bleed on the tank goes (a held Rending only).
        uint32 ClearBleed(Creature* owner);

        // Rule 148 (Atal'alarion's Fury): every registry hit the driver lands (Forked Lightning, the Volley) takes its
        // pct through `scale` at the hit (S0's BuffedPct with the boss's buff; capture the owning AI only). Unset: the
        // values' pct. Set after Arm (Arm clears it).
        void SetPctScale(std::function<float(float pct)> scale) { _scale = std::move(scale); }

        // Rule 12 (R-1, D8 request): the floor the held powers' bot shapes keep (Forked Lightning's Spread, Shield
        // Wall's front judge), the caller's FloorBounds(slot). Set BEFORE Arm (Arm raises the held shapes); kept
        // across Arm and Stop. Unset: no bounds.
        void SetBounds(BossMechanics::SpotBounds bounds) { _bounds = std::move(bounds); }
        void ClearBounds() { _bounds.reset(); }

        // The descriptor-owner option (R-1, D7H request): `mirror`'s descriptor (a unit the bots read as its own
        // encounter: a pit Defender) gets every held power's entries now, and each later Take's too (cast entry the
        // owner's). One mirror at a time (a new call replaces it, its old entries stay); Arm and Stop forget it, and
        // so does a Take that finds it dead (never an edit on a corpse, RF-1A MJ-1). A null mirror forgets it now.
        // Call after Arm.
        void MirrorDescriptorTo(Creature* owner, Creature* mirror);
        ObjectGuid Mirror() const { return _mirror; }

        // The held powers' bot entries into `d` (a boss that calls Mechanic::Describe after Arm or Take).
        void DescribePowers(BossMechanics::Descriptor& d, uint32 casterEntry) const;

        // Every end path (rule 6): the bar cancelled (alive) or reset, the shapes cancelled, the wards despawned, the
        // owner's bleeds and Frailty taken off every player, the look aura removed; the held powers forgotten. Logs
        // the summary line (rule 156) once per armed fight. Safe to call twice.
        void Stop(Creature* owner, char const* why);

        bool Armed() const { return _armed; }
        DefenderCounters const& Counters() const { return _counters; }
        DefenderKit const& Kit() const { return _kit; }
        // "powers=<names> fired=a/b/c/d/e/f kicks=N wards=N wardHeal=N forkHits=N maxBleed=N"
        std::string Summary() const;

    private:
        void Fire(Creature* owner, DefenderPower power);
        void OnBarEnded(Creature* owner, DungeonKit::BarResult const& r);
        void TickWards(Creature* owner, uint32 diff);
        void Log(char const* what, std::string const& detail) const;

        DefenderKit _kit;
        std::array<PowerClock, kDefenderPowerCount> _clocks{};
        DungeonKit::BarLatch _bars{ SunkenTempleRework::kLogDungeon, "defender" };  // re-made at Arm (_dungeon, _who)
        BossMechanics::MechanicHandle _judge;
        BossMechanics::MechanicHandle _spread;
        std::map<ObjectGuid, uint32> _wards;                // ward -> ms since its last tick
        DefenderCounters _counters;
        std::function<float(float)> _scale;
        std::optional<BossMechanics::SpotBounds> _bounds;
        ObjectGuid _mirror;
        std::string _who = "defender";
        std::string _dungeon = SunkenTempleRework::kLogDungeon;
        uint64 _nowMs = 0;
        uint32 _pollMs = 0;
        uint8 _held = 0;
        bool _armed = false;
    };
}

#endif
