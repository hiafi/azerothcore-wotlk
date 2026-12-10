"""
The Blackrock Depths list item effects (healer trinket effects, 2026-12-09; .agents/plans/healer-trinket-effects/, user
pick A): Undying Ember's Equip. The item is blackrock_depths.py (Lord Incendius); the hard mode effects are
blackrock_depths_hard_mode_effects.py.

The effect is `scale="budget"` on the `vanilla_dungeon` ladder: the declared numbers are the Heroic tier's (66 Epic,
the ladder's effect reference); the Normal tier (60 Rare) and the three empowered tiers (76 / 86 / 96 Epic) carry
copies (lib/item_spell_copies.py) of the Equip, the ember and the burst, the burst's heal scaled through potency. The
threshold, the duration and the internal cooldown stay. The scripts are modules/mod-dungeon-bosses
src/HealerTrinkets/healer_trinkets.cpp (ids mirrored in HealerTrinketsLogic.h).

Ids: the `blackrock_depths_items` reservation 206830-206899 (source/ids.yaml); 206830-206853 are
blackrock_depths_hard_mode_effects.py, this file takes 206854-206857, 206858-206899 spare.

  206854  Undying Ember     Equip: PROC_TRIGGER_SPELL. Landed helpful spells (magic and none class, positive: heals,
                            heal over time applications, buffs and shields; periodic ticks and triggered spells never
                            roll), 100%, no internal cooldown in spell_proc. spell_brd_item_undying_ember: the
                            wearer's own spell (not an item's) on a living friendly unit, the wearer included, one per
                            cast, and only while the wearer has no Burnt Out (206857); the data casts the tier's 206855
                            on that unit.
  206855  Smoldering Ember  10 sec on the ally, a visible DUMMY aura, effect 1 amount 30 = the health threshold in
                            percent; one per ally per wearer (a new one refreshes it). spell_proc: any damage taken
                            (TRIGGERED_CAN_PROC: a boss's triggered spell counts too), 100%, 1 charge.
                            spell_brd_item_smoldering_ember: the ally alive and below the threshold after the hit, the
                            wearer on the map, alive and without Burnt Out; then the ally casts the tier's 206856 on
                            itself for the wearer (the wearer's spell power and crit), the wearer gets Burnt Out, and
                            the charge ends the ember.
  206856  Ember's Rebirth   the burst: a heal, spell power potency 150 (heal, T 1.5 sec).
  206857  Burnt Out         30 sec on the wearer (the internal cooldown): a visible debuff marker; while it lasts the
                            wearer places no ember and no ember of the wearer's bursts. One spell for every tier.

**"Your helpful spells"** (user ruling 2026-12-09, docs/Systems.md section 5): any landed spell the wearer casts on an
ally (positive, friendly target, self included), not only heals. Self-only spells never count (user decision
2026-12-09, option B): a spell whose every effect lands on the caster only (a seal, a form, a mount, tracking, a craft,
a self buff); a heal or another spell that can take an ally still counts when cast on yourself (IsSelfOnlySpell,
HealerTrinketsLogic.h). Item procs get no Proc Chance; one roll per cast.

**Sizing** (the wailing_caverns_effects.py "Sizing" method at the Heroic tier): the effect is worth about the stat
budget the 0.7 discount took off the trinket, 0.3 x 66 x 0.5625 = about 11 stat points: about 22 a second on the
method's 2,000 output (Naralex's Dreamcatcher pays about 30 healing a second before overhealing). Ember's Rebirth at
potency 150 (user decision 2026-12-09: double the first proposal of 75) heals about 3,080 at level 60 and 600 spell
power, and lands on a unit below 30% health, so it barely overheals. At most one burst every 30 sec (about 100
healing a second); at one burst every 50 sec in a pull, about 60 healing a second, above the method's 22 on purpose:
it pays only when someone is in danger. The internal cooldown (30 sec) was the plan's proposal, kept by the user. Every
payout carries SUPPRESS_CASTER_PROCS. The looks were not checked in game.
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.registry import pot_text, procs_on, scripted_by, spell

_TEXT_MASKS = {
    'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '',
    'Description_Lang_Mask': 16712190, 'AuraDescription_Lang_Mask': 16712190,
}

# Implicit targets (SharedDefines.h Targets)
_TARGET_UNIT_CASTER = 1
_TARGET_UNIT_TARGET_ALLY = 21

_ATTR0_PASSIVE = 0x00000040
_ATTR0_AURA_IS_DEBUFF = 0x04000000
_ATTR0_NO_IMMUNITIES = 0x20000000
_ATTR3_SUPPRESS_CASTER_PROCS = 0x00010000

_DMG_CLASS_MAGIC = 1

# spell_proc (SpellMgr.h)
_PROC_FLAG_DONE_SPELL_NONE_DMG_CLASS_POS = 0x00000400
_PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_POS = 0x00004000
_PROC_FLAG_TAKEN_DAMAGE = 0x00100000
_PROC_SPELL_TYPE_HEAL = 0x2
_PROC_SPELL_TYPE_NO_DMG_HEAL = 0x4
_PROC_SPELL_PHASE_HIT = 0x2
_PROC_HIT_NORMAL_OR_CRITICAL = 0x1 | 0x2
_PROC_ATTR_TRIGGERED_CAN_PROC = 0x2

# "Your helpful spells": landed positive magic and none class spells (0x4400; periodic ticks are not in the flags), a
# heal or a spell that neither heals nor damages (a buff, a shield, a heal over time's application).
_HELPFUL_SPELLS = _PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_POS | _PROC_FLAG_DONE_SPELL_NONE_DMG_CLASS_POS
_HELPFUL_TYPES = _PROC_SPELL_TYPE_HEAL | _PROC_SPELL_TYPE_NO_DMG_HEAL

# Stock looks and icons, read from Spell.dbc by spell (none checked in game yet).
_SV_FIRE_WARD = 290             # Fire Ward 543 (a ward of flame on the ally)
_SV_FLASH_HEAL = 3077           # Flash Heal 2061
_ICON_CAUTERIZE = 1930          # Cauterize 60211
_ICON_FIRE_BLAST = 12           # Fire Blast 2136 (a spent spark)

# A payout's time basis (the Deadmines items' precedent: an off-GCD proc payout).
_PROC_PAYOUT_MS = 1500
# The ember's reach from the wearer: far enough that the ally its helpful spell landed on is always in it.
_PAYOUT_RANGE = 100.0

# Undying Ember
_EMBER_MS = 10000
_EMBER_THRESHOLD_PCT = 30
_EMBER_ICD_MS = 30000           # Burnt Out: the plan's proposed value
_REBIRTH_POTENCY = 150.0


def _raw(desc: str = '', aura_desc: str = '', spell_level: int = 0, **more) -> dict:
    return {'SpellClassSet': 0, 'EquippedItemClass': -1, 'SpellLevel': spell_level, 'CastingTimeIndex': 1,
            'Description_Lang_enUS': desc, 'AuraDescription_Lang_enUS': aura_desc, **_TEXT_MASKS, **more}


# =====================================================================================================================
# Lord Incendius

# --- Undying Ember (trinket, Equip) ----------------------------------------------------------------------------------

burnt_out_206857 = spell(
    id=206857, name='Burnt Out', school=School.FIRE, attributes=_ATTR0_AURA_IS_DEBUFF | _ATTR0_NO_IMMUNITIES,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=_EMBER_ICD_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, implicit_target_a=_TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_FIRE_BLAST,
    notes='Blackrock Depths list, Undying Ember: the internal cooldown, cast by the wearer on itself (triggered) from '
          'spell_brd_item_smoldering_ember when one of its embers bursts. 30 s (the plan\'s proposal), a visible DUMMY '
          'marker: while it lasts spell_brd_item_undying_ember places no ember and no ember of the wearer\'s bursts. '
          'A debuff (AURA_IS_DEBUFF), so the wearer cannot right-click it away; no dispel type, so nothing dispels '
          'it. NO_IMMUNITIES (the Cannon Master Willey debuffs\' shape): an immune wearer (Divine Shield, Ice Block, '
          'a Fire immunity) still gets it, and an immunity that purges harmful effects cannot strip it (review '
          'finding 3). One spell for every tier (no text names it, so no tier copies it). SUPPRESS_CASTER_PROCS. '
          'Look: Fire Blast icon 12.',
    raw_overrides=_raw('Your Undying Ember cannot burst.', 'Your Undying Ember cannot burst.', spell_level=1,
                       AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS),
)

embers_rebirth_206856 = spell(
    id=206856, name="Ember's Rebirth", school=School.FIRE, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=0,
    effects=[Effect(type=EffectType.HEAL, sp_potency=_REBIRTH_POTENCY, potency_kind='heal',
                    time_basis_ms=_PROC_PAYOUT_MS, implicit_target_a=_TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_CAUTERIZE,
    notes='Blackrock Depths list, Undying Ember: the burst, cast by the ally on itself (triggered) from '
          'spell_brd_item_smoldering_ember with the wearer as the original caster, so it takes the wearer\'s spell '
          'power, healing bonuses and crit (Spell::EffectHeal) and needs no range or sight from the wearer. Spell '
          'power potency 150 (heal, T 1.5 s, an off-GCD payout): about 3,080 at 66 and 600 spell power. DefenseType '
          'MAGIC (a DmgClass NONE heal would get no spell power). SUPPRESS_CASTER_PROCS: it feeds no proc. '
          'The base amount (the potency\'s level part) reads the casting ally\'s level, the bonus the wearer\'s: '
          'near-level groups differ by a few points; casting it from the wearer instead would bring back range, '
          'sight and a dead wearer (review finding 4, kept). '
          'Look: stock Flash Heal SV 3077, Cauterize icon 1930.',
    raw_overrides=_raw('Heals you for {pot1}.', spell_level=1, DefenseType=_DMG_CLASS_MAGIC,
                       SpellVisualID_1=_SV_FLASH_HEAL, AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS),
)

smoldering_ember_206855 = spell(
    id=206855, name='Smoldering Ember', school=School.FIRE, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=_PAYOUT_RANGE, duration_ms=_EMBER_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=_EMBER_THRESHOLD_PCT - 1,
                    implicit_target_a=_TARGET_UNIT_TARGET_ALLY)],
    spell_icon_id=_ICON_CAUTERIZE,
    notes='Blackrock Depths list, Undying Ember: the ember, cast by the wearer (triggered by 206854) on the unit its '
          'helpful spell landed on (the wearer included). 10 s, a visible DUMMY aura; effect 1 amount 30 = the '
          'health threshold in percent (every tier: a percent). One per ally per wearer: a new one refreshes the '
          'duration and the charge. spell_proc: any damage taken (0x100000), TRIGGERED_CAN_PROC (a boss\'s '
          'triggered spell counts), 100%, 1 charge. spell_brd_item_smoldering_ember: the ally alive and below 30% of '
          'its health after the hit, the wearer on the map, alive and without Burnt Out 206857; then the ally casts '
          'the tier\'s 206856 on itself for the wearer, the wearer gets 206857, and the spent charge ends the ember. A '
          'killing blow ends it unspent. No dispel type. SUPPRESS_CASTER_PROCS (placing it raises no helpful proc). '
          '100 yd (a triggered cast still checks range). Look: stock Fire Ward SV 290, Cauterize icon 1930.',
    raw_overrides=_raw('If you fall below $s1% health, the ember bursts and heals you for '
                       + pot_text(embers_rebirth_206856) + '.',
                       'Below $s1% health the ember bursts, healing you for ' + pot_text(embers_rebirth_206856) + '.',
                       spell_level=1, SpellVisualID_1=_SV_FIRE_WARD, ProcTypeMask=_PROC_FLAG_TAKEN_DAMAGE,
                       ProcChance=100, ProcCharges=1, AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS),
)
procs_on(smoldering_ember_206855, proc_flags=_PROC_FLAG_TAKEN_DAMAGE, attributes_mask=_PROC_ATTR_TRIGGERED_CAN_PROC,
         chance=100.0, charges=1)
scripted_by(smoldering_ember_206855, 'spell_brd_item_smoldering_ember')

undying_ember_206854 = spell(
    id=206854, name='Undying Ember', school=School.FIRE, attributes=_ATTR0_PASSIVE, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PROC_TRIGGER_SPELL,
                    trigger_spell=smoldering_ember_206855.id, implicit_target_a=_TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_CAUTERIZE,
    notes='Blackrock Depths list, Undying Ember (Lord Incendius, trinket, Intellect), the Equip (healer trinket '
          'effects, user pick A): a passive PROC_TRIGGER_SPELL aura that casts 206855 on the unit the helpful spell '
          'landed on. spell_proc: landed helpful magic and none class spells (0x4400; periodic ticks are not in the '
          'flags), heal or no-heal type, hit phase, normal or critical, 100%, no internal cooldown (the burst carries '
          'it: Burnt Out 206857, 30 s, the plan\'s proposal). Triggered spells never roll (no TRIGGERED_CAN_PROC). '
          'spell_brd_item_undying_ember: the wearer\'s own spell (not an item\'s), its target alive and friendly (the '
          'wearer included: "your helpful spells", user 2026-12-09), one ember per cast (an area heal or a group buff '
          'embers its first target), and none while the wearer has Burnt Out. Item auras get no Proc Chance. '
          'scale="budget": the copy carries its own ember and burst.',
    raw_overrides=_raw('Your helpful spells leave a Smoldering Ember on the target for $206855d. If the target falls '
                       'below $206855s1% health while it lasts, the ember bursts and heals it for '
                       + pot_text(embers_rebirth_206856) + f'. A burst stops your embers for {_EMBER_ICD_MS // 1000} '
                       'sec.', ProcTypeMask=_HELPFUL_SPELLS, ProcChance=100),
)
procs_on(undying_ember_206854, proc_flags=_HELPFUL_SPELLS, spell_type_mask=_HELPFUL_TYPES,
         spell_phase_mask=_PROC_SPELL_PHASE_HIT, hit_mask=_PROC_HIT_NORMAL_OR_CRITICAL, chance=100.0)
scripted_by(undying_ember_206854, 'spell_brd_item_undying_ember')
