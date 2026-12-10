"""
The Blackrock Spire list item effects (tank trinket effects, 2026-12-10; .agents/plans/tank-trinket-effects/, user pick
A): Heart of the Scale's Use, which replaces the kept stock Use 17275 (+20 Fire resistance, 20 Fire damage to melee
attackers, both dead at level 60). The item is blackrock_spire.py (Overlord Wyrmthalak); the hard mode effects are
blackrock_spire_hard_mode_effects.py.

The effect is `scale="budget"` on the `vanilla_dungeon` ladder: the declared numbers are the Heroic tier's (66 Epic,
the ladder's effect reference); the Normal tier (61 Rare) and the three empowered tiers (76 / 86 / 96 Epic) carry
copies (lib/item_spell_copies.py) of the Use (its armor, a stat aura) and of the burn (its base potency). The duration,
the cooldown and the proc row stay. Pure data: no script.

Ids: the `blackrock_spire_items` reservation 206800-206829 (source/ids.yaml); 206800-206811 are
blackrock_spire_hard_mode_effects.py, this file takes 206812-206816 (206814-206816 are the caster and melee trinkets
below), 206817-206829 spare.

  206812  Heart of the Scale  Use (2 min, off the GCD): 12 sec on the wearer. Effect 1 PROC_TRIGGER_SPELL: a melee
                              attack taken (auto attack or melee-class ability, triggered ones included) that lands
                              (normal, critical, partly or fully blocked, or absorbed: hit mask normal, critical,
                              block, absorb), 100%, casts 206813 at the attacker; a 1.5 sec internal cooldown
                              (user ruling 2026-12-10). Effect 2 armor +1,000 (MOD_RESISTANCE, physical; a stat
                              aura, so it grows with the tier).
  206813  Scale Burn          Fire, the attacker, base potency 40 (no spell power or attack power coefficient; rebase
                              exempt: about 107 on average at level 60 on the Heroic tier); ALWAYS_HIT, so it never
                              misses (an immune unit is still immune).

**User rule (2026-12-10): the fire damage scales with the trinket's item level only**, a flat number for a given item
level. The burn is a base potency line with no spell power and no attack power coefficient (sp_potency and ap_potency
0, so EffectBonusMultiplier is 0 and no spell_bonus_data row: Unit::SpellDamageBonusDone adds no power), rebase exempt
(the Shard of the Phylactery and Saved by the Bell shape), so its size comes from the tier copy's base potency alone:
40 x the tier's budget ratio. Two things still move it a little, as for every potency spell: the base reads the
wearer's level (C(L); flat at the level 60 cap), and the wearer's done-% modifiers, Versatility and spell crit apply
(DefenseType MAGIC). It carries SPELL_ATTR3_ALWAYS_HIT so it never misses (a level 63 boss would otherwise dodge about
17% of a spell's hits); immunity is checked first, so a Fire-immune unit still takes nothing, and the level-based
partial resist roll (about 15 Fire resistance on a level 63 boss) still applies.

**Melee attackers only, in combat only**: the proc row takes melee hits only (0x28), so only a unit striking the
wearer in melee is burned, and it is in combat with the wearer by then. TRIGGERED_CAN_PROC: a boss's melee ability cast
as a triggered spell (a script or a SmartAI CAST_TRIGGERED) counts too. No loop: the burn is magic class, so it never
fires a melee-taken proc, and it carries SUPPRESS_CASTER_PROCS.

**A 1.5 sec internal cooldown** on the proc row (user ruling 2026-12-10, review finding 1; docs/Systems.md section 5:
internal cooldowns are the throttle where attempts scale with target count or haste). A boss on a 2.0 sec swing still
burns on every landed hit, so the boss sizing below holds. A pack is capped at one burn per 1.5 sec, at most 8 per
12 sec Use (about 860 on the Heroic tier, against about 500 from one boss), not one per hit of each attacker (about
2,000 to 3,200 from a 4 to 5 mob pack without it). The cooldown is the wearer's aura's, shared by every attacker.

**Sizing** (the wailing_caverns_effects.py "Sizing" method at the Heroic tier, against the tank targets: about 750 DPS
and 80 sec survival, the tank sim boss hitting 2,250 to 2,750 before armor every 2.0 sec): the 0.7 discount takes about
11 stat points off the trinket (0.3 x 66 x 0.5625), about 1.1% of a tank's output; split about half to the burn and
half to the armor. Burn: half of 1.1% of 750 DPS is about 4 DPS, about 500 every 2 min; a boss swinging every 2 sec
lands about 4 to 5 of its 6 swings in 12 sec (the rest avoided), so about 107 a hit (the 1.5 sec internal cooldown
never drops a 2.0 sec swing). Armor: +1,000 armor on a tank near
9,000 against a level 63 attacker (armor / (armor + 7,285)) cuts physical damage taken by about 6% for 12 sec, about
0.6% over the 2 min: the other half. Every payout carries SUPPRESS_CASTER_PROCS. The looks were not checked in game.

**The caster and melee trinkets** (dps trinket effects stage 1, 2026-12-10, .agents/plans/dps-trinket-effects/, user
pick A; dps_trinket_kit.py has the shared rules). Both replace a kept stock spell and are `scale="budget"`; the scripts
are modules/mod-dungeon-bosses src/DpsTrinkets/dps_trinkets.cpp.

  206814  Heart of Wyrmthalak     Equip (replaces the stock 22321's Flame Lash 27656): a passive
                                  PROC_TRIGGER_SPELL aura. spell_proc: landed melee swings and abilities (0x14),
                                  damage type, hit phase, normal or critical, 15%, 15 sec internal cooldown; the engine
                                  casts the tier's 206815 at the enemy hit. spell_brs_item_heart_of_wyrmthalak: the
                                  wearer's own hit, an enemy a payout may reach, one roll per cast.
  206815  Flame Lash              Fire, base potency 160 only (rebase exempt: about 428 at level 60 on the Heroic
                                  tier). One every 15 sec at best, about 1 every 22 sec: about 19 damage a second.
  206816  Smolderweb's Eye        Use (replaces the stock 13213's poison Use 17330): 2 min, off the GCD,
                                  30 yd, the enemy poisoned for base potency 150 a tick only (rebase exempt, 2 sec
                                  ticks: about 535 a tick at level 60 on the Heroic tier), 5 ticks in 10 sec, about
                                  2,675 every 2 min: about 22 damage a second. Dispel type Poison.
                                  spell_brs_item_smolderwebs_eye: CheckCast refuses a target a payout may not reach.
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.registry import pot_text, procs_on, scripted_by, spell

from source.items import dps_trinket_kit as kit

_TEXT_MASKS = {
    'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '',
    'Description_Lang_Mask': 16712190, 'AuraDescription_Lang_Mask': 16712190,
}

# Implicit targets (SharedDefines.h Targets)
_TARGET_UNIT_CASTER = 1
_TARGET_UNIT_TARGET_ENEMY = 6

_ATTR1_NO_REFLECTION = 0x00000080
_ATTR3_SUPPRESS_CASTER_PROCS = 0x00010000
_ATTR3_ALWAYS_HIT = 0x00040000  # never misses; immunity is checked before it (WorldObject::SpellHitResult)

_DMG_CLASS_MAGIC = 1
_AURA_MOD_RESISTANCE = 22
_SCHOOL_MASK_NORMAL = 1         # MOD_RESISTANCE misc value: armor

# spell_proc (SpellMgr.h)
_PROC_FLAG_TAKEN_MELEE_AUTO_ATTACK = 0x00000008
_PROC_FLAG_TAKEN_SPELL_MELEE_DMG_CLASS = 0x00000020
_PROC_SPELL_TYPE_MASK_ALL = 0x7
_PROC_HIT_NORMAL = 0x1          # a partly blocked, glancing or crushing hit is normal too (DamageInfo)
_PROC_HIT_CRITICAL = 0x2
_PROC_HIT_BLOCK = 0x40          # partial or full block: a fully blocked hit carries no NORMAL, but it still struck
_PROC_HIT_ABSORB = 0x400        # partial or full absorb: a hit a shield soaked still struck
_PROC_ATTR_TRIGGERED_CAN_PROC = 0x2     # a boss's melee ability cast as a triggered spell counts too
_MELEE_TAKEN = _PROC_FLAG_TAKEN_MELEE_AUTO_ATTACK | _PROC_FLAG_TAKEN_SPELL_MELEE_DMG_CLASS    # 0x28
_STRUCK = _PROC_HIT_NORMAL | _PROC_HIT_CRITICAL | _PROC_HIT_BLOCK | _PROC_HIT_ABSORB        # 0x443

# Stock looks and icons: the stock Heart of the Scale Use 17275's (SV 290, Fire Ward's, and icon 31).
_SV_HEART_OF_THE_SCALE = 290
_ICON_HEART_OF_THE_SCALE = 31

# A payout's time basis (the Deadmines items' precedent: an off-GCD proc payout).
_PROC_PAYOUT_MS = 1500
_BURN_RANGE = 40.0

# Heart of the Scale
_SCALES_MS = 12000
_SCALES_COOLDOWN_MS = 120000
_SCALES_ARMOR = 1000
_BURN_POTENCY = 40.0
_BURN_INTERNAL_COOLDOWN_MS = 1500   # under a 2.0 sec boss swing; caps a pack (user ruling 2026-12-10)


def _raw(desc: str = '', aura_desc: str = '', spell_level: int = 0, **more) -> dict:
    return {'SpellClassSet': 0, 'EquippedItemClass': -1, 'SpellLevel': spell_level, 'CastingTimeIndex': 1,
            'Description_Lang_enUS': desc, 'AuraDescription_Lang_enUS': aura_desc, **_TEXT_MASKS, **more}


# =====================================================================================================================
# Overlord Wyrmthalak

# --- Heart of the Scale (trinket, Use) -------------------------------------------------------------------------------

scale_burn_206813 = spell(
    id=206813, name='Scale Burn', school=School.FIRE, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=_BURN_RANGE, duration_ms=0,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_potency=_BURN_POTENCY, potency_kind='direct',
                    rebase_exempt=True,  # a flat amount per item level, not the potency rebase (user rule 2026-12-10)
                    time_basis_ms=_PROC_PAYOUT_MS, implicit_target_a=_TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=_ICON_HEART_OF_THE_SCALE,
    notes='Blackrock Spire list, Heart of the Scale: the burn, cast by the wearer (triggered by 206812) at the unit '
          'that struck it in melee. Fire, base potency 40 only (user rule 2026-12-10: a flat number for a given item '
          'level; no spell power or attack power coefficient, so EffectBonusMultiplier 0 and no spell_bonus_data '
          'row), rebase exempt, T 1.5 s (an off-GCD payout): about 102 to 112 at level 60 on the Heroic tier; the '
          'tier copies scale the base potency by the tier\'s budget ratio. DefenseType MAGIC (spell crit and done-% '
          'mods apply; a DmgClass NONE damage spell would get no done-% mods). 40 yd (a triggered cast still checks '
          'range). ALWAYS_HIT (never misses; immunity still applies). NO_REFLECTION, SUPPRESS_CASTER_PROCS. Look: '
          'no visual of its own (the stock damage shield had none), the stock icon 31.',
    raw_overrides=_raw('Deals {pot1} Fire damage to the attacker.', spell_level=1, DefenseType=_DMG_CLASS_MAGIC,
                       AttributesEx=_ATTR1_NO_REFLECTION,
                       AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS | _ATTR3_ALWAYS_HIT),
)

heart_of_the_scale_206812 = spell(
    id=206812, name='Heart of the Scale', school=School.FIRE, cast_time_ms=0, cooldown_ms=_SCALES_COOLDOWN_MS,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=_SCALES_MS,
    effects=[
        Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PROC_TRIGGER_SPELL, trigger_spell=scale_burn_206813.id,
               implicit_target_a=_TARGET_UNIT_CASTER),
        Effect(type=EffectType.APPLY_AURA, apply_aura=_AURA_MOD_RESISTANCE, base_points=_SCALES_ARMOR - 1,
               misc_value=_SCHOOL_MASK_NORMAL, implicit_target_a=_TARGET_UNIT_CASTER),
    ],
    spell_icon_id=_ICON_HEART_OF_THE_SCALE,
    notes='Blackrock Spire list, Heart of the Scale (Overlord Wyrmthalak, trinket, no primary), the Use (tank trinket '
          'effects, user pick A; replaces the stock 17275): 2 min cooldown, off the GCD (StartRecoveryCategory 0), a '
          'visible 12 s buff on the wearer. Effect 1 PROC_TRIGGER_SPELL: spell_proc melee attacks taken (auto attacks '
          'and melee-class abilities, 0x28, triggered ones included: TRIGGERED_CAN_PROC), every spell type, no '
          'phase mask (TAKEN flags ignore it), hit mask normal, critical, block or absorb (a partly blocked hit is '
          'normal, a fully blocked one carries only block; a dodge, parry or miss never struck), 100%, a 1.5 s '
          'internal cooldown (user ruling 2026-12-10: a boss on a 2.0 s swing burns on every hit, a pack at most 8 '
          'times per Use); the engine casts 206813 at the proc target, '
          'which for a hit taken is the attacker. Effect 2 armor +1,000 (MOD_RESISTANCE, physical; BasePoints 999 + '
          'DieSides 1; a stat aura: the tier copies scale it). Item auras get no Proc Chance. A positive aura on the '
          'caster, so the bots\' "use trinket" action presses it. SUPPRESS_CASTER_PROCS. Pure data. scale="budget": '
          'the copy carries its own armor, burn and proc row. Look: the stock 17275 (SV 290, icon 31).',
    raw_overrides=_raw('Your scales burn for $d. Enemies that strike you in melee take ' + pot_text(scale_burn_206813)
                       + ' Fire damage, and your armor is increased by $s2.',
                       'Melee attackers take Fire damage. Armor increased by $s2.',
                       SpellVisualID_1=_SV_HEART_OF_THE_SCALE, StartRecoveryCategory=0, StartRecoveryTime=0,
                       ProcTypeMask=_MELEE_TAKEN, ProcChance=100, AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS),
)
procs_on(heart_of_the_scale_206812, proc_flags=_MELEE_TAKEN, spell_type_mask=_PROC_SPELL_TYPE_MASK_ALL,
         hit_mask=_STRUCK, attributes_mask=_PROC_ATTR_TRIGGERED_CAN_PROC, chance=100.0,
         cooldown_ms=_BURN_INTERNAL_COOLDOWN_MS)

# =====================================================================================================================
# The caster and melee trinkets (dps trinket effects stage 1, 2026-12-10)

_SV_FLAME_LASH = 4759           # the plan's pick
_ICON_FLAME_LASH = 678
_ICON_HEART = 502
_SV_POISON = 19                 # Poison 18197 (the Stinging Viper's look)
_ICON_POISON = 68

_WYRMTHALAK_CHANCE = 15.0
_WYRMTHALAK_ICD_MS = 15000
_FLAME_LASH_POTENCY = 160.0
_SMOLDERWEB_POTENCY = 150.0     # a tick
_SMOLDERWEB_TICK_MS = 2000
_SMOLDERWEB_MS = 10000
_SMOLDERWEB_RANGE = 30.0

# --- Heart of Wyrmthalak 22321 (Overlord Wyrmthalak, trinket, Equip) -------------------------------------------------

flame_lash_206815 = spell(
    id=206815, name='Flame Lash', school=School.FIRE, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=kit.PAYOUT_RANGE, duration_ms=0,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_potency=_FLAME_LASH_POTENCY, potency_kind='direct',
                    rebase_exempt=True,  # a flat amount per item level (user rule 2026-12-10)
                    time_basis_ms=kit.PAYOUT_MS, implicit_target_a=kit.TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=_ICON_FLAME_LASH,
    notes='Blackrock Spire list, Heart of Wyrmthalak: the lash, cast by the engine (triggered by 206814) at the enemy '
          'hit. Fire, base potency 160 only, rebase exempt, T 1.5 s: about 428 at level 60 on the Heroic tier; the '
          'tier copies scale it. DefenseType MAGIC, ALWAYS_HIT, NO_REFLECTION, SUPPRESS_CASTER_PROCS. Look: SV 4759, '
          'icon 678.',
    raw_overrides=kit.payout_raw('Lashes the enemy with flame for {pot1} Fire damage.', SpellVisualID_1=_SV_FLAME_LASH),
)

heart_of_wyrmthalak_206814 = kit.equip_aura(
    206814, 'Heart of Wyrmthalak', School.FIRE,
    [Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PROC_TRIGGER_SPELL, trigger_spell=flame_lash_206815.id,
            implicit_target_a=kit.TARGET_UNIT_CASTER)],
    'Your melee hits have a chance to lash the target with flame for ' + pot_text(flame_lash_206815)
    + ' Fire damage. This cannot occur more than once every 15 sec.',
    _ICON_HEART,
    'Blackrock Spire list, Heart of Wyrmthalak 22321 (Overlord Wyrmthalak, trinket), the Equip (dps trinket effects, '
    'user pick A; replaces the kept stock 27656): a passive PROC_TRIGGER_SPELL aura. spell_proc: landed melee swings '
    'and abilities (0x14), damage type, hit phase, normal or critical, 15%, 15 s internal cooldown. '
    'spell_brs_item_heart_of_wyrmthalak: the wearer\'s own hit (not an item\'s), an enemy a payout may reach, one '
    'roll per cast. Item auras get no Proc Chance. scale="budget": the copy carries its own Flame Lash.',
    proc_type_mask=kit.MELEE_HITS, proc_chance=int(_WYRMTHALAK_CHANCE),
)
procs_on(heart_of_wyrmthalak_206814, proc_flags=kit.MELEE_HITS, spell_type_mask=kit.PROC_SPELL_TYPE_DAMAGE,
         spell_phase_mask=kit.PROC_SPELL_PHASE_HIT, hit_mask=kit.PROC_HIT_NORMAL_OR_CRITICAL,
         chance=_WYRMTHALAK_CHANCE, cooldown_ms=_WYRMTHALAK_ICD_MS)
scripted_by(heart_of_wyrmthalak_206814, 'spell_brs_item_heart_of_wyrmthalak')

# --- Smolderweb's Eye 13213 (Mother Smolderweb, trinket, Use) --------------------------------------------------------

smolderwebs_eye_206816 = spell(
    id=206816, name="Smolderweb's Eye", school=School.NATURE, cast_time_ms=0, cooldown_ms=kit.ITEM_USE_COOLDOWN_MS,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=_SMOLDERWEB_RANGE, duration_ms=_SMOLDERWEB_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DAMAGE, base_potency=_SMOLDERWEB_POTENCY,
                    potency_kind='periodic', rebase_exempt=True,  # a flat amount per item level (user rule)
                    amplitude=_SMOLDERWEB_TICK_MS, implicit_target_a=kit.TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=_ICON_POISON,
    notes="Blackrock Spire list, Smolderweb's Eye 13213 (Mother Smolderweb, trinket), the Use (dps trinket effects, "
          'user pick A; replaces the kept stock 17330): 2 min cooldown, off the GCD, 30 yd, the enemy poisoned: '
          'Nature, base potency 150 a tick only, rebase exempt, a tick every 2 s for 10 s (about 535 a tick at level '
          '60 on the Heroic tier, about 2,675 in all); the tier copies scale it. Dispel type Poison, DefenseType '
          'MAGIC, ALWAYS_HIT, NO_REFLECTION, SUPPRESS_CASTER_PROCS. spell_brs_item_smolderwebs_eye: CheckCast refuses '
          'a target a payout may not reach (not in combat, under a breakable crowd control, on a player\'s side). '
          'An enemy Use with an explicit target: the bots\' "use trinket" presses it at their target (playerbots '
          'b231cf67). Look: stock Poison 18197 (SV 19, icon 68).',
    raw_overrides=kit.payout_raw('Poisons the enemy for {pot1} Nature damage every $t1 sec for $d.',
                                 'Poisoned: {pot1} Nature damage every $t1 sec.', DispelType=kit.DISPEL_POISON,
                                 SpellVisualID_1=_SV_POISON, StartRecoveryCategory=0, StartRecoveryTime=0),
)
scripted_by(smolderwebs_eye_206816, 'spell_brs_item_smolderwebs_eye')
