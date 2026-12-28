"""
Classless enchants W6, Molten Earth (epic): the spells
(`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md` section 5, Molten Earth (epic)). Ids, numbers and
definitions: `lib/mystic_enchants_w6/molten_earth.py`. Shared pieces: `lib/mystic_enchants_kit.py`. Scripts:
`src/server/scripts/Custom/custom_enchant_molten_earth.cpp`.

- 227510: the hidden aura of the slotted enchant. Its spell_proc row is every Fire magic hit that crit (family 0,
  phase HIT, triggered casts too: Fire Nova's eruption and Living Bomb's blast are triggered); the script keeps clause
  2 and drops Flametongue Attack, then casts Super Hot. Its removal takes Super Hot and Super Heated away.
- 227511 Molten Earth: the patch a landed Lava Lash (Ice Lash and Lava Sweep count; Lava Sweep's main target only)
  leaves under its target, cast triggered by spell_custom_molten_earth_lash. Flamestrike's shape: EFFECT_0 30% [start]
  at once to the enemies within 8 yd of the target (TARGET_DEST_TARGET_ENEMY, area enemies), EFFECT_1 a dynamic object
  for 4 sec that burns the enemies standing in it, 30% [start] over the 4 sec (7.5 a tick at a 1.5 sec time basis, so
  the 4 ticks are worth the hit). Both on melee attack power plus a quarter on spell power (decision 2,
  kit.STRIKE_HIT_SP_SHARE). Shaman family with one of Fire Nova's damage bits, d1 b18 (0x40000): every Fire Nova
  talent mask (Molten Fury, Call of Flame, Elemental Fury, Fire Empowerment, Improved Stormstrike, ...) contains it, so
  the patch takes them; Fire Nova's other bit d1 b31 is kept out, so Super Heated's shaman mask (which names d1 b31)
  never sees the patch. Magic class, rolls its own hit and crit per target; SUPPRESS_CASTER_PROCS (no Flametongue, no
  Super Hot, no proc of the shaman's from it). The look is Flamestrike 2120's.
- 227512 Super Hot: the buff, 15 sec (default). EFFECT_0 is the percent the next Lava Lash gains; the lash's script
  reads it at the cast, raises every target's hit and spends it (then grants Super Heated).
- 227513 Super Heated: visible, one charge, 15 sec (default). SPELLMOD_DAMAGE +30% on the direct mage Fire spells
  (family 3: Fireball, Fire Blast, Flamestrike, Scorch, Pyroblast, Dragon's Breath, Blast Wave, Frostfire Bolt, Living
  Bomb's blast, Meteor). The engine spends the charge (Player::RemoveSpellMods, no spell_proc row), as Quickening
  Frost 226921.
- 227514 Super Heated: the hidden companion (DO_NOT_DISPLAY) for the shaman family, the same +30% and one charge on
  Flame Shock's hit, Lava Burst and Fire Nova's eruption. One aura cannot name two families (SpellInfo::IsAffected), so
  the two go together; spell_custom_molten_earth_super_heated takes the other away when either goes.
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School, SpellModOp
from lib.dsl.dungeon_kit import kit_raw
from lib.dsl.registry import custom_attr, pot_text, procs_on, scripted_by, spell
from lib.mystic_enchants_w5 import fire_watch as FW
from lib.mystic_enchants_w6 import molten_earth as P

FAMILY_MAGE = 3
FAMILY_SHAMAN = 11
# The patch's own class bit: Fire Nova damage 8349's d1 b18. Every reader of Fire Nova's damage names it (live
# spell_dbc scan, 2026-12-28: Call of Flame 16038/16160/16161, Elemental Fury 16089/60184-60188, Maelstrom Weapon 51530
# crit damage, Molten Fury 202365-202367, Improved Stormstrike 202402, Fire Empowerment 202561, Lightning Mastery
# 202568, Unrelenting Storm 202572, Fusion of Elements 202576), no spell_proc row names it, and only Fire Nova 8349 and
# its ranks carry it.
PATCH_D1 = 0x40000
# Super Heated's masks: the direct Fire spells of each family (live spell_dbc and stock Spell.dbc, 2026-12-28; every
# other carrier of these bits is an NPC or test spell no player casts).
SUPER_HEATED_MAGE = (
    # Fireball, Fire Blast, Flamestrike, Scorch, Pyroblast, Dragon's Breath
    0x1 | 0x2 | 0x4 | 0x10 | 0x400000 | 0x800000,
    0x40 | 0x1000 | 0x10000,                       # Blast Wave, Frostfire Bolt, Living Bomb's blast 44461
    0x20,                                          # Meteor's impact 200096 (71757 Deep Freeze's damage is inert here)
)
SUPER_HEATED_SHAMAN = (
    0x10000000,                                    # Flame Shock (its direct hit; SPELLMOD_DAMAGE skips the DoT)
    0x1000 | 0x80000000,                           # Lava Burst (and its overload copy), Fire Nova damage 8349 (d1 b31)
    0,
)
TARGET_UNIT_DEST_AREA_ENEMY = 16
TARGET_DEST_DYNOBJ_ENEMY = 28
TARGET_DEST_TARGET_ENEMY = 53
DEFENSE_MAGIC = 1
ATTR1_NO_REFLECTION = 0x80
VISUAL_FLAMESTRIKE = 10383          # Flamestrike 2120: the pillar and the burning ground
PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG = 0x10000
PROC_SPELL_TYPE_DAMAGE = 0x1
PROC_SPELL_PHASE_HIT = 0x2
PROC_HIT_CRITICAL = 0x2
PROC_ATTR_TRIGGERED_CAN_PROC = 0x2
SCHOOL_MASK_FIRE = 4
SUPER_HEATED_TEXT = f'Your next direct Mage or Shaman Fire spell deals {P.SUPER_HEATED_PCT}% more damage.'

molten_earth_patch_227511 = spell(
    id=P.SPELL_MOLTEN_EARTH_PATCH, name='Molten Earth', school=School.FIRE, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=kit.RANGE_ANY,
    duration_ms=P.PATCH_DURATION_MS,
    effects=[
        Effect(type=EffectType.SCHOOL_DAMAGE, ap_potency=P.PATCH_AP_POTENCY,
               sp_potency=P.PATCH_AP_POTENCY * P.PATCH_SP_SHARE, potency_kind='direct',
               implicit_target_a=TARGET_DEST_TARGET_ENEMY, implicit_target_b=TARGET_UNIT_DEST_AREA_ENEMY,
               radius_yards=P.PATCH_RADIUS_YARDS),
        Effect(type=EffectType.PERSISTENT_AREA_AURA, apply_aura=AuraType.PERIODIC_DAMAGE, amplitude=P.PATCH_TICK_MS,
               ap_potency=P.PATCH_DOT_AP_POTENCY / P.PATCH_TICKS,
               sp_potency=P.PATCH_DOT_AP_POTENCY / P.PATCH_TICKS * P.PATCH_SP_SHARE, potency_kind='periodic',
               time_basis_ms=1500, implicit_target_a=TARGET_DEST_DYNOBJ_ENEMY, radius_yards=P.PATCH_RADIUS_YARDS),
    ],
    spell_icon_id=P.ICON_PATCH,
    notes='Classless enchants W6, Molten Earth: the burning patch, cast triggered by spell_custom_molten_earth_lash at '
          'the main target of a landed Lava Lash, Ice Lash or Lava Sweep (clause 1). EFFECT_0 30% [start] at once to '
          'every enemy within 8 yd of the target; EFFECT_1 a 4 sec dynamic object at that spot '
          '(TARGET_DEST_DYNOBJ_ENEMY takes EFFECT_0\'s destination) burning the enemies in it for 30% over the 4 sec '
          '[start] (7.5 a tick, time basis 1.5 sec). Melee attack power plus a quarter on spell power (decision 2). '
          'Shaman family, d1 b18 (Fire '
          'Nova\'s talents), not d1 b31 (Super Heated). Magic class: its own hit and crit roll per target. No procs '
          '(SUPPRESS_CASTER_PROCS). Flamestrike\'s look.',
    raw_overrides=kit_raw(
        f'Deals {{pot1}} Fire damage to enemies within {P.PATCH_RADIUS_YARDS:g} yards and burns enemies standing in '
        'the patch for {pot2.total} Fire damage over $d.',
        'Burning for {pot2} Fire damage every $t2 sec.', instant=True,
        AttributesEx=ATTR1_NO_REFLECTION, AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS, DefenseType=DEFENSE_MAGIC,
        ProcChance=101, SpellClassSet=FAMILY_SHAMAN, SpellClassMask_2=PATCH_D1, SpellLevel=P.SPELL_LEVEL,
        SpellVisualID_1=VISUAL_FLAMESTRIKE),
)

super_hot_227512 = spell(
    id=P.SPELL_SUPER_HOT, name='Super Hot', school=School.FIRE, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=P.BUFF_DURATION_S * 1000, effects=[kit.self_aura(AuraType.DUMMY, P.SUPER_HOT_PCT)],
    spell_icon_id=P.ICON_SUPER_HOT,
    notes='Classless enchants W6, Molten Earth: Super Hot (clause 2), from a Fire spell crit (the enchant aura\'s '
          'proc). EFFECT_0 is the percent the next Lava Lash, Ice Lash or Lava Sweep gains; their script reads it at '
          'the cast, raises every target\'s hit and spends it. No class mask, no spell modifier. 15 sec (default), '
          'visible, never saved, gone on death and with the enchant.',
    raw_overrides=kit_raw(
        'Your next Lava Lash deals $s1% more damage.', 'Your next Lava Lash deals $s1% more damage.', instant=True,
        AttributesEx=kit.ATTR1_NO_THREAT, AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS),
)
custom_attr(super_hot_227512, kit.ATTR0_CU_AURA_CANNOT_BE_SAVED)


def _super_heated(spell_id: int, family: int, masks: tuple[int, int, int], hidden: bool):
    mask_columns = {f'EffectSpellClassMaskA_{word + 1}': value for word, value in enumerate(masks) if value}
    return spell(
        id=spell_id, name='Super Heated', school=School.FIRE, attributes=kit.ATTR0_DO_NOT_DISPLAY if hidden else 0,
        cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
        duration_ms=P.BUFF_DURATION_S * 1000,
        effects=[kit.self_aura(AuraType.ADD_PCT_MODIFIER, P.SUPER_HEATED_PCT, misc_value=int(SpellModOp.DAMAGE))],
        spell_icon_id=P.ICON_SUPER_HEATED,
        notes='Classless enchants W6, Molten Earth: Super Heated (clause 2), granted when a Lava Lash spends Super '
              'Hot. ' + ('The hidden companion of 227513 for the shaman family' if hidden else 'Visible; the mage '
              'family') + ': SPELLMOD_DAMAGE +30% [start] on the direct Fire spells of its family, one charge '
              '(ProcCharges 1, no spell_proc row: Player::RemoveSpellMods spends it), 15 sec (default). Never saved, '
              'gone on death and with the enchant; spell_custom_molten_earth_super_heated removes the other one with '
              'it.',
        raw_overrides=kit_raw(SUPER_HEATED_TEXT, SUPER_HEATED_TEXT, instant=True, ProcCharges=1,
                              AttributesEx=kit.ATTR1_NO_THREAT, AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS,
                              SpellClassSet=family, **mask_columns),
    )


super_heated_227513 = _super_heated(P.SPELL_SUPER_HEATED, FAMILY_MAGE, SUPER_HEATED_MAGE, hidden=False)
super_heated_shaman_227514 = _super_heated(P.SPELL_SUPER_HEATED_SHAMAN, FAMILY_SHAMAN, SUPER_HEATED_SHAMAN,
                                           hidden=True)
for _buff in (super_heated_227513, super_heated_shaman_227514):
    custom_attr(_buff, kit.ATTR0_CU_AURA_CANNOT_BE_SAVED)
    scripted_by(_buff, 'spell_custom_molten_earth_super_heated')

_PATCH_HIT_AVG = pot_text(molten_earth_patch_227511, effect=1, variant='avg')

molten_earth_227510 = kit.enchant_aura(
    P.SPELL_MOLTEN_EARTH_AURA, 'Molten Earth',
    # spell_dbc.AuraDescription_Lang_enUS is varchar(550): the slotted aura carries a short form of both clauses,
    # the hit written out (the clause texts on the scroll stay whole).
    f'Your Lava Lash leaves Molten Earth under the target, dealing {_PATCH_HIT_AVG} Fire damage to enemies within '
    f'{P.PATCH_RADIUS_YARDS:g} yards and more over '
    f'{P.PATCH_DURATION_MS // 1000} sec. Fire Nova talents affect it. Fire spell crits grant Super Hot: your next Lava '
    f'Lash deals {P.SUPER_HOT_PCT}% more damage, then grants Super Heated: your next direct Mage or Shaman Fire spell '
    f'deals {P.SUPER_HEATED_PCT}% more damage. Flametongue Attack does not count. Ice Lash and Lava Sweep count as '
    'Lava Lash.',
    icon=P.ICON, school=School.FIRE,
    notes='Classless enchants W6, Molten Earth: the slotted enchant aura (hidden, never saved), which also grants '
          'Super Hot on a Fire spell crit (spell_custom_molten_earth_enchant). Its removal takes Super Hot and both '
          'Super Heated auras away.',
    ProcTypeMask=PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG, ProcChance=100,
)
# Family 0 (mage and shaman Fire spells, and any other Fire hit): every Fire magic hit that crit, at the hit, triggered
# casts too. The script keeps clause 2 and drops Flametongue Attack (Lava Lash and its twins are melee hits, never
# this flag; the patch suppresses its procs).
procs_on(molten_earth_227510, PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG, school_mask=SCHOOL_MASK_FIRE,
         spell_type_mask=PROC_SPELL_TYPE_DAMAGE, spell_phase_mask=PROC_SPELL_PHASE_HIT, hit_mask=PROC_HIT_CRITICAL,
         attributes_mask=PROC_ATTR_TRIGGERED_CAN_PROC, chance=100)
scripted_by(molten_earth_227510, 'spell_custom_molten_earth_enchant')

# Lava Lash and its twins (each counts as Lava Lash): the patch and Super Hot's spend. Fire Watch's list is the one
# list of every Lava Lash twin.
for _lash in FW.LAVA_LASH_SPELLS:
    scripted_by(_lash, 'spell_custom_molten_earth_lash')
