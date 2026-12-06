"""
Zul'Gurub build WP-S0: the instance's own spells, the framework slice 216330-216369 (ZulGurubRework.h
kSpellsFramework; .agents/plans/zul-gurub-build/zul-gurub-build.HANDOFF.md s3.2.5, s3.3). S0's, then the
orchestrator's:

  216330         Blood Offering: the altar's offering (SPEC rulings 34, 37; Df-8): "a visual and a sound, 500 damage to
                 the player as flavor". Cast by the offerer on themself (triggered) when the altar accepts; bound to
                 spell_zg_blood_offering (ZulGurubKit.cpp), which stops the amount at the offerer's health minus 1 (the
                 offering never kills). The sound is the altar's (SoundEntries 7594, played by go_zg_altar).
  216331         Intoxicating Venom: the stock Razzashi Venombrood (14532) trash cast, as a copy of 24596 whose drunk
                 lasts 1 minute (user 2026-12-06). Stock's Inebriate 100 sobers one point every 9 s (15 minutes);
                 spell_zg_intoxicating_venom makes the player fully drunk while the aura holds and gives back the
                 earlier drunk value when it ends. The Venombrood's SmartAI casts it (rev_intoxicating_venom_zul_gurub).
  216332-216369  spare (the framework: a WP asks the orchestrator)

The Edge of Madness credit spell 216040 is D8's (the first id of its slice; Df-17); the instance reports it.
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.registry import scripted_by, spell

from ._common import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR1_NO_REDIRECTION,
    ATTR1_NO_REFLECTION,
    ATTR1_NO_THREAT,
    ATTR2_CANT_CRIT,
    ATTR3_ALWAYS_HIT,
    ATTR3_IGNORE_CASTER_MODIFIERS,
    ATTR4_NO_CAST_LOG,
    SPELL_BLOOD_OFFERING,
    SPELL_INTOXICATING_VENOM,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    kit_raw,
)
from ._visuals import JK_OFFERING

_S0 = "Zul'Gurub build WP-S0, the framework slice"
_OFFERING_SCRIPT = 'spell_zg_blood_offering'
_OFFERING_DAMAGE = 500                  # ruling 37 (ZulGurubRework.h kOfferingDamage)
_ICON_BLOOD = 146                       # Blood Leech 22644 (stock Spell.dbc SpellIconID, read 2026-12-03)
_ATTR2_IGNORE_LINE_OF_SIGHT = 0x00000004
_DEFENSE_MAGIC = 1

blood_offering_216330 = spell(
    id=SPELL_BLOOD_OFFERING, name='Blood Offering', school=School.SHADOW, dispel=0, mechanic=0, cast_time_ms=0,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=0,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_points=_OFFERING_DAMAGE, die_sides=0,
                    implicit_target_a=TARGET_UNIT_CASTER,
                    potency_excluded="Zul'Gurub S0: a flat 500 as flavor (ruling 37), not a potency value")],
    spell_icon_id=_ICON_BLOOD,
    notes=f'{_S0}: the altar offering (rulings 34, 37). The offerer casts it on themself (triggered) when an altar '
          'accepts the offering: 500 shadow, never resisted, never a crit, no threat, the Blood Leech burst SV 2376 '
          '(_visuals JK_OFFERING). spell_zg_blood_offering caps the amount at the offerer\'s health minus 1.',
    raw_overrides=kit_raw('Offers your blood to the loa: $s1 Shadow damage to you.', instant=True,
                          SpellVisualID_1=JK_OFFERING, DefenseType=_DEFENSE_MAGIC, InterruptFlags=0,
                          PreventionType=0,
                          AttributesEx=ATTR1_NO_THREAT | ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION,
                          AttributesEx2=_ATTR2_IGNORE_LINE_OF_SIGHT | ATTR2_CANT_CRIT,
                          AttributesEx3=ATTR3_ALWAYS_HIT | ATTR3_IGNORE_CASTER_MODIFIERS,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)
scripted_by(blood_offering_216330, _OFFERING_SCRIPT)


# --- the Venombrood's venom (trash) -----------------------------------------------------------------------------------

_VENOM_SCRIPT = 'spell_zg_intoxicating_venom'
_VENOM_MS = 60000                       # user 2026-12-06: drunk for 1 minute
_ICON_VENOM = 1736                      # stock 24596's SpellIconID
_SV_VENOM = 7296                        # stock 24596's SpellVisualID_1
_RANGE_INDEX_COMBAT = 2                 # stock 24596's RangeIndex (melee reach)

intoxicating_venom_216331 = spell(
    id=SPELL_INTOXICATING_VENOM, name='Intoxicating Venom', school=School.NATURE, dispel=0, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=5.0, duration_ms=_VENOM_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_VENOM,
    notes=f'{_S0}: the stock Razzashi Venombrood (14532) cast, every 11-13 s on its victim. A copy of 24596 without '
          'its Inebriate 100 (stock: a 40 s debuff, then 15 minutes drunk). spell_zg_intoxicating_venom sets '
          'the player fully drunk on apply and gives back the earlier drunk value on removal (not on death, which '
          'already sobers). Same look (SV 7296, icon 1736), same range, no dispel, as stock.',
    raw_overrides=kit_raw('Chance to fall down.\nChance to drop melee weapon in combat.\nLasts $d.',
                          'Chance to fall down.\nChance to drop melee weapon in combat.', instant=True,
                          SpellVisualID_1=_SV_VENOM, RangeIndex=_RANGE_INDEX_COMBAT),
)
scripted_by(intoxicating_venom_216331, _VENOM_SCRIPT)
