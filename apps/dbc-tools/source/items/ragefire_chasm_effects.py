"""
The Ragefire Chasm list item effects (healer trinket effects, 2026-12-09; .agents/plans/healer-trinket-effects/, user
pick A): Shard of the Blood Filled Orb's Equip. The item is ragefire_chasm.py (Jergosh the Invoker); the hard mode
effects are ragefire_chasm_hard_mode_effects.py.

The effect is `scale="budget"` on the `vanilla_dungeon` ladder: the declared numbers are the Heroic tier's (66 Epic,
the ladder's effect reference); the Normal tier (18 Rare) and the three empowered tiers (76 / 86 / 96 Epic) carry
copies (lib/item_spell_copies.py). The buff's Haste rating rides the secondary curve's ratio; the chance and the
internal cooldown stay. The script is modules/mod-dungeon-bosses src/HealerTrinkets/healer_trinkets.cpp (ids
mirrored in HealerTrinketsLogic.h).

Ids: the `ragefire_chasm_items` reservation 213500-213539 (source/ids.yaml); 213500-213507 are
ragefire_chasm_hard_mode_effects.py, this file takes 213508-213513, 213514-213539 spare.

  213508  Shard of the Blood Filled Orb  Equip: PROC_TRIGGER_SPELL. Landed helpful spells (magic and none class,
                                         positive: heals, heal over time applications, buffs and shields; periodic
                                         ticks and triggered spells never roll), 15%, 40 sec internal cooldown.
                                         spell_rfc_item_shard_of_the_blood_filled_orb: the wearer's own spell (not an
                                         item's) on a living friendly unit, the wearer included; one roll per cast.
  213509  Orb's Quickening               10 sec on the wearer: Haste rating +60 (MOD_RATING, the stock haste mask).

The caster and melee trinkets (dps trinket effects stage 1, 2026-12-10, .agents/plans/dps-trinket-effects/, user pick
A; dps_trinket_kit.py has the shared rules; scripts in src/DpsTrinkets/dps_trinkets.cpp):

  213510  Searing Blade Talisman         Equip: PROC_TRIGGER_SPELL. Harmful spell critical strikes (magic and none
                                         class, 0x11000), 100%, 15 sec internal cooldown; the engine casts the tier's
                                         213511 at the enemy hit. spell_rfc_item_searing_blade_talisman: the wearer's
                                         own spell, an enemy a payout may reach, one roll per cast.
  213511  Searing Blade                  Fire, 2 sec ticks for 6 sec, base potency 45 a tick only (rebase exempt:
                                         about 161 a tick at level 60 on the Heroic tier).
  213512  Eye of the Earthborer          Equip: PROC_TRIGGER_SPELL. Weapon critical strikes (melee and ranged swings
                                         and abilities, 0x154), 50%, 15 sec internal cooldown; the engine casts the
                                         tier's 213513 at the enemy hit. spell_rfc_item_eye_of_the_earthborer: as
                                         the Talisman.
  213513  Earthborer Eruption            Physical, base potency 235 only (rebase exempt: about 629 at level 60 on the
                                         Heroic tier, before armor); no dodge, parry or block.

**"Your helpful spells"** (user ruling 2026-12-09, docs/Systems.md section 5): any landed spell the wearer casts on an
ally (positive, friendly target, self included), not only heals. Self-only spells never count (user decision
2026-12-09, option B): a spell whose every effect lands on the caster only (a seal, a form, a mount, tracking, a craft,
a self buff); a heal or another spell that can take an ally still counts when cast on yourself (IsSelfOnlySpell,
HealerTrinketsLogic.h). Item procs get no Proc Chance; one roll per cast.

**Sizing** (the wailing_caverns_effects.py "Sizing" method at the Heroic tier): the effect is worth about the stat
budget the 0.7 discount took off the trinket, 0.3 x 66 x 0.5625 = about 11 stat points. At about 0.65 landed helpful
casts a second a proc comes every 40 + 1 / (0.65 x 0.15) = about 50 sec, so the buff is up about 20% of the time:
60 x 0.2 = about 12 Haste rating on average (Thunder Lizard's Horn: 100 x 15 / 120 = 12.5; Token of the Reprieve:
60 Crit rating for 10 sec on a 30 sec internal cooldown). 60 Haste rating is 6% at level 60. Every payout carries
SUPPRESS_CASTER_PROCS. The looks were not checked in game.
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

_ATTR0_PASSIVE = 0x00000040
_ATTR3_SUPPRESS_CASTER_PROCS = 0x00010000

# MOD_RATING mask CR_HASTE_MELEE | CR_HASTE_RANGED | CR_HASTE_SPELL (Thunderous Bellow 218564's): on the level 60
# secondary curve, so each tier's copy takes the secondary-curve ratio.
_HASTE_RATING_MASK = (1 << 17) | (1 << 18) | (1 << 19)

# spell_proc (SpellMgr.h)
_PROC_FLAG_DONE_SPELL_NONE_DMG_CLASS_POS = 0x00000400
_PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_POS = 0x00004000
_PROC_SPELL_TYPE_HEAL = 0x2
_PROC_SPELL_TYPE_NO_DMG_HEAL = 0x4
_PROC_SPELL_PHASE_HIT = 0x2
_PROC_HIT_NORMAL_OR_CRITICAL = 0x1 | 0x2

# "Your helpful spells": landed positive magic and none class spells (0x4400; periodic ticks are not in the flags), a
# heal or a spell that neither heals nor damages (a buff, a shield, a heal over time's application).
_HELPFUL_SPELLS = _PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_POS | _PROC_FLAG_DONE_SPELL_NONE_DMG_CLASS_POS
_HELPFUL_TYPES = _PROC_SPELL_TYPE_HEAL | _PROC_SPELL_TYPE_NO_DMG_HEAL

# Stock looks and icons, read from Spell.dbc by spell (none checked in game yet).
_SV_MIND_QUICKENING = 4370      # Mind Quickening 23723 (the Mind Quickening Gem's Use)
_ICON_BLOOD_FURY = 1662         # Blood Fury 20572
_ICON_BLOOD_LINK = 3224         # Blood Link 72202 (an orb of blood)

# Shard of the Blood Filled Orb
_SHARD_CHANCE = 15.0
_SHARD_ICD_MS = 40000
_QUICKENING_MS = 10000
_QUICKENING_HASTE_RATING = 60   # 6% at level 60 (10 rating a percent)


def _raw(desc: str = '', aura_desc: str = '', spell_level: int = 0, **more) -> dict:
    return {'SpellClassSet': 0, 'EquippedItemClass': -1, 'SpellLevel': spell_level, 'CastingTimeIndex': 1,
            'Description_Lang_enUS': desc, 'AuraDescription_Lang_enUS': aura_desc, **_TEXT_MASKS, **more}


# =====================================================================================================================
# Jergosh the Invoker

# --- Shard of the Blood Filled Orb (trinket, Equip) ------------------------------------------------------------------

orbs_quickening_213509 = spell(
    id=213509, name="Orb's Quickening", school=School.SHADOW, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=_QUICKENING_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_RATING,
                    base_points=_QUICKENING_HASTE_RATING - 1, misc_value=_HASTE_RATING_MASK,
                    implicit_target_a=_TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_BLOOD_FURY,
    notes='Ragefire Chasm list, Shard of the Blood Filled Orb: the buff, cast by the wearer on itself (triggered by '
          '213508; TARGET_UNIT_CASTER, so the ally the helpful spell landed on is not its target). 10 s, Haste rating '
          '+60 (MOD_RATING, the stock melee + ranged + spell haste mask 917504; BasePoints 59 + DieSides 1; 6% at '
          'level 60), no stacks: a new one refreshes it (the 40 s internal cooldown is longer than the buff). Spell '
          'haste: it shortens casts and every GCD (Systems.md section 3). MOD_RATING on haste rides the secondary '
          'curve: each tier\'s copy takes the secondary-curve ratio. Visible, not passive. SUPPRESS_CASTER_PROCS. '
          'Look: stock Mind Quickening SV 4370, Blood Fury icon 1662.',
    raw_overrides=_raw('Increases your haste rating by $s1 for $d.', 'Haste rating increased by $s1.', spell_level=1,
                       SpellVisualID_1=_SV_MIND_QUICKENING, AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS),
)

shard_of_the_blood_filled_orb_213508 = spell(
    id=213508, name='Shard of the Blood Filled Orb', school=School.SHADOW, attributes=_ATTR0_PASSIVE,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PROC_TRIGGER_SPELL,
                    trigger_spell=orbs_quickening_213509.id, implicit_target_a=_TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_BLOOD_LINK,
    notes='Ragefire Chasm list, Shard of the Blood Filled Orb (Jergosh the Invoker, trinket, Spirit), the Equip '
          '(healer trinket effects, user pick A): a passive PROC_TRIGGER_SPELL aura that casts 213509 on the wearer. '
          'spell_proc: landed helpful magic and none class spells (0x4400; periodic ticks are not in the flags), heal '
          'or no-heal type (a buff, a shield or a heal over time\'s application lands with no heal), hit phase, '
          'normal or critical, 15%, 40 s internal cooldown (about one buff every 50 s at 0.65 helpful casts a '
          'second: module docstring). Triggered spells never roll (no TRIGGERED_CAN_PROC). '
          'spell_rfc_item_shard_of_the_blood_filled_orb: the wearer\'s own spell (not an item\'s), its target alive '
          'and friendly (the wearer included: "your helpful spells", user 2026-12-09); one roll per cast (an area '
          'heal or a group buff rolls for its first target). Item auras get no Proc Chance. scale="budget": the copy '
          'carries its own buff and proc row.',
    raw_overrides=_raw('Your helpful spells have a $h% chance to grant you $213509s1 haste rating for $213509d.',
                       ProcTypeMask=_HELPFUL_SPELLS, ProcChance=int(_SHARD_CHANCE)),
)
procs_on(shard_of_the_blood_filled_orb_213508, proc_flags=_HELPFUL_SPELLS, spell_type_mask=_HELPFUL_TYPES,
         spell_phase_mask=_PROC_SPELL_PHASE_HIT, hit_mask=_PROC_HIT_NORMAL_OR_CRITICAL, chance=_SHARD_CHANCE,
         cooldown_ms=_SHARD_ICD_MS)
scripted_by(shard_of_the_blood_filled_orb_213508, 'spell_rfc_item_shard_of_the_blood_filled_orb')

# =====================================================================================================================
# The caster and melee trinkets (dps trinket effects stage 1, 2026-12-10; dps_trinket_kit.py has the shared rules)

# Stock looks and icons, read from Spell.dbc by spell (none checked in game yet).
_SV_SEARING_PAIN = 945          # Searing Pain 5676
_ICON_SEARING_PAIN = 816        # Searing Pain 5676
_ICON_SEARING_GOLDEN_BLADE = 140    # Searing Golden Blade 15973 (a burning blade)
_SV_IMPALE = 121                # Impale 15860 (spikes bursting from the ground)
_ICON_IMPALE = 251              # Impale 15860
_ICON_EARTHBORER_ACID = 636     # Earthborer Acid 18070 (the dungeon's earthborers)

# Searing Blade Talisman
_TALISMAN_ICD_MS = 15000
_SEAR_MS = 6000
_SEAR_TICK_MS = 2000
_SEAR_POTENCY = 45.0            # a tick
# Eye of the Earthborer
_EYE_CHANCE = 50.0
_EYE_ICD_MS = 15000
_ERUPTION_POTENCY = 235.0

# --- Searing Blade Talisman (Taragaman the Hungerer, trinket, Equip; option B) --------------------------------------

searing_blade_213511 = spell(
    id=213511, name='Searing Blade', school=School.FIRE, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=kit.PAYOUT_RANGE, duration_ms=_SEAR_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DAMAGE, base_potency=_SEAR_POTENCY,
                    potency_kind='periodic', rebase_exempt=True,  # a flat amount per item level (user rule)
                    amplitude=_SEAR_TICK_MS, implicit_target_a=kit.TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=_ICON_SEARING_PAIN,
    notes='Ragefire Chasm list, Searing Blade Talisman: the sear, cast by the wearer (triggered by 213510) on the '
          'enemy its spell critically struck. Fire, base potency 45 a tick only (no spell power coefficient), rebase '
          'exempt, a tick every 2 s for 6 s (3 ticks): about 160 a tick, 481 a sear, at level 60 on the Heroic tier; '
          'the tier copies scale it. One per target per wearer: a new sear replaces the old (the engine refreshes '
          'the same caster\'s aura). No dispel type. DefenseType MAGIC, ALWAYS_HIT, NO_REFLECTION, '
          'SUPPRESS_CASTER_PROCS (its ticks feed nothing of the wearer\'s items that roll; a tick still raises a '
          'periodic event, which the Backup Drive leaves out by the same attribute). Look: stock Searing Pain 5676 '
          '(SV 945, icon 816).',
    raw_overrides=kit.payout_raw('Sears the enemy for {pot1} Fire damage every $t1 sec for $d.',
                                 'Seared: {pot1} Fire damage every $t1 sec.', SpellVisualID_1=_SV_SEARING_PAIN),
)

searing_blade_talisman_213510 = kit.equip_aura(
    213510, 'Searing Blade Talisman', School.FIRE,
    [Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PROC_TRIGGER_SPELL, trigger_spell=searing_blade_213511.id,
            implicit_target_a=kit.TARGET_UNIT_CASTER)],
    'Your damaging spell critical strikes sear the target for ' + pot_text(searing_blade_213511)
    + f' Fire damage every $213511t1 sec for $213511d. This cannot occur more than once every '
    f'{_TALISMAN_ICD_MS // 1000} sec.',
    _ICON_SEARING_GOLDEN_BLADE,
    'Ragefire Chasm list, Searing Blade Talisman (Taragaman the Hungerer, trinket, Intellect), the Equip (dps trinket '
    'effects, user pick B): a passive PROC_TRIGGER_SPELL aura that casts 213511 on the enemy struck. spell_proc: '
    'landed harmful magic and none class spells (0x11000; periodic ticks are not in the flags), damage type, hit '
    'phase, critical only, 100%, 15 s internal cooldown (an area crit sears one target: the cooldown starts on the '
    'first). spell_rfc_item_searing_blade_talisman: the wearer\'s own spell (not an item\'s) that deals damage, the '
    'enemy alive, attackable, in combat, not under a breakable crowd control and not on a player\'s side. Item '
    'auras get no Proc Chance. scale="budget": the copy carries its own sear and proc row.',
    proc_type_mask=kit.HARMFUL_SPELLS, proc_chance=100,
)
procs_on(searing_blade_talisman_213510, proc_flags=kit.HARMFUL_SPELLS, spell_type_mask=kit.PROC_SPELL_TYPE_DAMAGE,
         spell_phase_mask=kit.PROC_SPELL_PHASE_HIT, hit_mask=kit.PROC_HIT_CRITICAL, chance=100.0,
         cooldown_ms=_TALISMAN_ICD_MS)
scripted_by(searing_blade_talisman_213510, 'spell_rfc_item_searing_blade_talisman')

# --- Eye of the Earthborer (Oggleflint, trinket, Equip) --------------------------------------------------------------

earthborer_eruption_213513 = spell(
    id=213513, name='Earthborer Eruption', school=School.NORMAL, attributes=kit.ATTR0_NO_ACTIVE_DEFENSE,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0,
    range_yards=kit.PAYOUT_RANGE, duration_ms=0,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_potency=_ERUPTION_POTENCY, potency_kind='direct',
                    rebase_exempt=True,  # a flat amount per item level (user rule 2026-12-10)
                    time_basis_ms=kit.PAYOUT_MS, implicit_target_a=kit.TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=_ICON_EARTHBORER_ACID,
    notes='Ragefire Chasm list, Eye of the Earthborer: the eruption, cast by the wearer (triggered by 213512) on the '
          'enemy its critical strike hit. Physical, base potency 235 only (no attack power coefficient), rebase '
          'exempt, T 1.5 s: about 629 on average at level 60 on the Heroic tier before armor; the tier copies scale '
          'it. Armor applies (a designer call: the plan left it open; Ripclaw\'s Pounce precedent): DefenseType '
          'MELEE (melee crit) with NO_ACTIVE_DEFENSE (no dodge, parry or block) and ALWAYS_HIT (no miss). '
          'NO_REFLECTION, SUPPRESS_CASTER_PROCS. Look: stock Impale 15860 (SV 121), Earthborer Acid icon 636.',
    raw_overrides=kit.payout_raw('An earthborer erupts under the enemy for {pot1} Physical damage.',
                                 defense=kit.DMG_CLASS_MELEE, SpellVisualID_1=_SV_IMPALE),
)

eye_of_the_earthborer_213512 = kit.equip_aura(
    213512, 'Eye of the Earthborer', School.NORMAL,
    [Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PROC_TRIGGER_SPELL,
            trigger_spell=earthborer_eruption_213513.id, implicit_target_a=kit.TARGET_UNIT_CASTER)],
    'Your melee and ranged critical strikes have a chance to make an earthborer erupt under the target for '
    + pot_text(earthborer_eruption_213513) + f' Physical damage. This cannot occur more than once every '
    f'{_EYE_ICD_MS // 1000} sec.',
    _ICON_IMPALE,
    'Ragefire Chasm list, Eye of the Earthborer (Oggleflint, trinket, Agility), the Equip (dps trinket effects, user '
    'pick A): a passive PROC_TRIGGER_SPELL aura that casts 213513 on the enemy struck. spell_proc: landed melee and '
    'ranged auto attacks and abilities (0x154), damage type, hit phase, critical only, 50%, 15 s internal cooldown '
    '(about one eruption every 20 s at 0.4 weapon crits a second). spell_rfc_item_eye_of_the_earthborer: the '
    'wearer\'s own hit (not an item\'s), the enemy alive, attackable, in combat, not under a breakable crowd control '
    'and not on a player\'s side. Item auras get no Proc Chance. scale="budget": the copy carries its own eruption and '
    'proc row.',
    proc_type_mask=kit.WEAPON_HITS, proc_chance=int(_EYE_CHANCE),
)
procs_on(eye_of_the_earthborer_213512, proc_flags=kit.WEAPON_HITS, spell_type_mask=kit.PROC_SPELL_TYPE_DAMAGE,
         spell_phase_mask=kit.PROC_SPELL_PHASE_HIT, hit_mask=kit.PROC_HIT_CRITICAL, chance=_EYE_CHANCE,
         cooldown_ms=_EYE_ICD_MS)
scripted_by(eye_of_the_earthborer_213512, 'spell_rfc_item_eye_of_the_earthborer')
