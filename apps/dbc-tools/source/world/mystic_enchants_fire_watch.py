"""
Classless enchants W5, Fire Watch: the spells (`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md`
section 4 batch 5, Fire Watch). Ids, numbers and definitions: `lib/mystic_enchants_w5/fire_watch.py`. Shared pieces:
`lib/mystic_enchants_kit.py`. Scripts: `src/server/scripts/Custom/custom_enchant_fire_watch.cpp`.

- 227310: the hidden aura of the slotted enchant. Its removal takes the Fire Watch stacks 227313 away.
- 227311 Explosive Charge: the charge a landed Lava Lash (or Ice Lash, which counts as it) puts on its target, one per
  caster, 3 sec. It explodes when it expires or its target dies (spell_custom_fire_watch_charge); a new Lash on a
  charged target explodes the old charge first. No dispel type.
- 227312 Explosive Charge: the explosion at the charge's place: 40% melee attack power as Fire (ruled A) to the
  enemies within 8 yd that are in combat with the caster. Family 0 with no class mask (no shaman or Lava Lash
  modifier reaches it), melee class with no active defense (each target rolls its own hit; it can miss, never be
  dodged or parried), suppresses the caster's procs.
- 227313 Fire Watch: the hunter's stacks, up to 5 for 15 sec. The trap damage hook (MysticEnchants::TrapDamage) gives
  one per trap hit or tick (at most one a second) and raises each trap hit and tick by 5% per stack. No class mask and
  no spell modifier: both trap DoTs snapshot their done bonus, so only the per-hit hook can apply it.

Lava Lash 60103, Ice Lash 226361 and Lava Sweep 227471 carry spell_custom_fire_watch_lash beside their stock bindings
(Lava Sweep: a charge on its main target only).
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import kit_raw
from lib.dsl.registry import custom_attr, pot_text, scripted_by, spell
from lib.mystic_enchants_w5 import fire_watch as P

TARGET_UNIT_TARGET_ENEMY = 6
TARGET_UNIT_DEST_AREA_ENEMY = 16
TARGET_DEST_DEST = 87
DMG_CLASS_NONE, DMG_CLASS_MELEE = 0, 2
ATTR0_NO_ACTIVE_DEFENSE = 0x00200000    # never dodged, parried or blocked
RANGE_ANY = 50000.0                     # script-cast: a spell without a range gets almost none
VISUAL_CHARGE = 10692                   # Living Bomb 44457's: a bomb ticking on the target
VISUAL_BLAST = 10389                    # Explosive Trap Effect 13812's: the trap's explosion

explosive_charge_blast_227312 = spell(
    id=P.SPELL_EXPLOSIVE_CHARGE_BLAST, name='Explosive Charge', school=School.FIRE,
    attributes=ATTR0_NO_ACTIVE_DEFENSE, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=RANGE_ANY,
    effects=[
        Effect(type=EffectType.SCHOOL_DAMAGE, ap_potency=P.CHARGE_AP_POTENCY, potency_kind='direct',
               implicit_target_a=TARGET_DEST_DEST, implicit_target_b=TARGET_UNIT_DEST_AREA_ENEMY,
               radius_yards=float(P.CHARGE_RADIUS)),
    ],
    spell_icon_id=P.ICON_EXPLOSIVE_CHARGE,
    notes='Classless enchants W5, Fire Watch: the explosion of an Explosive Charge, cast by the shaman at the '
          'charge\'s place when it expires or its target dies. 40% melee attack power as Fire (ruled A) to the '
          'enemies within 8 yd that are in combat with the caster (spell_custom_fire_watch_blast). Family 0 with no '
          'class mask, melee class with NO_ACTIVE_DEFENSE (each target rolls its own hit, never a dodge or parry), '
          'suppresses the caster\'s procs. SpellLevel is Lava Lash\'s (the potency anchor).',
    raw_overrides=kit_raw(
        f'The charge explodes, dealing {{pot1}} Fire damage to enemies within {P.CHARGE_RADIUS} yards.', instant=True,
        AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS, DefenseType=DMG_CLASS_MELEE, ProcChance=101,
        SpellLevel=P.SPELL_LEVEL_LAVA_LASH, SpellVisualID_1=VISUAL_BLAST),
)
scripted_by(explosive_charge_blast_227312, 'spell_custom_fire_watch_blast')

_BLAST = pot_text(explosive_charge_blast_227312)
_BLAST_AVG = pot_text(explosive_charge_blast_227312, variant='avg')

explosive_charge_227311 = spell(
    id=P.SPELL_EXPLOSIVE_CHARGE, name='Explosive Charge', school=School.FIRE, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_ANY,
    duration_ms=P.CHARGE_DELAY_S * 1000,
    effects=[Effect(type=EffectType.APPLY_AURA, base_points=0, die_sides=0, implicit_target_a=TARGET_UNIT_TARGET_ENEMY,
                    apply_aura=AuraType.DUMMY)],
    spell_icon_id=P.ICON_EXPLOSIVE_CHARGE,
    notes='Classless enchants W5, Fire Watch: the charge a landed Lava Lash or Ice Lash puts on its target '
          '(spell_custom_fire_watch_lash), one per caster. Explodes into 227312 when it expires or its target dies '
          '(spell_custom_fire_watch_charge); a new Lash explodes the old charge first. No class set, no dispel type, '
          'damage class none (it never misses; the explosion rolls its own hits). Not saved.',
    raw_overrides=kit_raw(
        f'Explodes after $d, dealing {_BLAST} Fire damage to enemies within {P.CHARGE_RADIUS} yards.',
        f'Explodes for {_BLAST} Fire damage when this effect ends.', instant=True,
        AttributesEx=kit.ATTR1_NO_THREAT, AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS, DefenseType=DMG_CLASS_NONE,
        ProcChance=101, SpellLevel=P.SPELL_LEVEL_LAVA_LASH, SpellVisualID_1=VISUAL_CHARGE),
)
custom_attr(explosive_charge_227311, kit.ATTR0_CU_AURA_CANNOT_BE_SAVED)
scripted_by(explosive_charge_227311, 'spell_custom_fire_watch_charge')

fire_watch_227313 = spell(
    id=P.SPELL_FIRE_WATCH_BUFF, name='Fire Watch', school=School.FIRE, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=P.STACK_DURATION_S * 1000, effects=[kit.self_aura(AuraType.DUMMY, P.STACK_PCT)],
    spell_icon_id=P.ICON,
    notes='Classless enchants W5, Fire Watch: the stacks Immolation Trap and Explosive Trap damage give the hunter, up '
          'to 5 for 15 sec (MysticEnchants::TrapDamage, at most one a second). EFFECT_0 is the percent per stack, for '
          'the tooltip; the server reads EnchantFireWatch.h and raises each trap hit and tick itself. No class mask, '
          'no spell modifier. Not saved, and removed with the enchant aura.',
    raw_overrides=kit_raw(
        'Trap damage increased.', 'Immolation Trap and Explosive Trap damage increased by $s1% per stack.',
        instant=True, AttributesEx=kit.ATTR1_NO_THREAT, AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS,
        CumulativeAura=P.STACK_MAX),
)
custom_attr(fire_watch_227313, kit.ATTR0_CU_AURA_CANNOT_BE_SAVED)

fire_watch_227310 = kit.enchant_aura(
    P.SPELL_FIRE_WATCH_AURA, 'Fire Watch',
    ' '.join((P.CHARGE_TEXT.replace('dealing Fire damage', f'dealing {_BLAST_AVG} Fire damage', 1),
              P.STACKS_TEXT.replace(f'by {P.STACK_PCT}%', f'by ${P.SPELL_FIRE_WATCH_BUFF}s1%', 1))),
    icon=P.ICON, school=School.FIRE,
    notes='Classless enchants W5, Fire Watch: the slotted enchant aura (hidden, never saved). Its removal takes the '
          'Fire Watch stacks 227313 away (spell_custom_fire_watch_enchant).',
)
scripted_by(fire_watch_227310, 'spell_custom_fire_watch_enchant')

# Second bindings beside the stock ones: spell_sha_stoneskin_grant on all three, spell_custom_ice_lash on Ice Lash,
# spell_custom_lava_sweep on Lava Sweep.
for _lash in P.LAVA_LASH_SPELLS:
    scripted_by(_lash, 'spell_custom_fire_watch_lash')
