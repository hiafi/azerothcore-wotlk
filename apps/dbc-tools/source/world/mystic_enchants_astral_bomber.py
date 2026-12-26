"""
Classless enchants W2, Astral Bomber: the spells (`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md`
section 4, Astral Bomber). Ids, numbers and definitions: `lib/mystic_enchants_w2/astral_bomber.py`. Shared pieces:
`lib/mystic_enchants_kit.py`. Scripts: `src/server/scripts/Custom/custom_enchant_astral_bomber.cpp`.

- 226600: the hidden aura of the slotted enchant.
- 226601 Astral Flare (taught): Starfire 2912 as Fire and Arcane. Same cast, cost, range, potency, flags, druid family
  and class bit (SpellClassMask_1 0x4), so the Balance talents, glyphs and proc rows keyed on Starfire reach it, the
  Eclipse talent's row -48516 included (it counts as Starfire there through OriginalOf). Its hit casts 226603
  (spell_custom_astral_flare), as Starfire's hit casts 200337.
- 226602 Astral Plasma (taught): Starsurge 200333 as Fire and Arcane, with its own 10 sec cooldown (no category, as
  Starsurge has none). Starsurge's class bit (SpellClassMask_3 0x400000), so Shooting Stars, Starweaver, Celestial
  Alignment and Moonfury reach it; bound to spell_dru_starsurge for the Starweaver and Moonfury capstones.
- 226603 Astral Flare's cleave: 200337 as Fire and Arcane. It shares Starfire's bit as 200337 does, counts as 200337
  (never as Starfire, so it triggers no Eclipse), and is cast triggered, so no proc row without TRIGGERED_CAN_PROC sees
  it. spell_dru_starfall_aoe drops the main target, as for 200337.
- 226604: clause 3's hidden aura. Its spell_proc row is every direct Fire hit (family 0);
  spell_custom_astral_bomber_lunar keeps Fireball and Fire Blast and enters Lunar Eclipse through
  MysticEnchants::Eclipse::TryTrigger.
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import Effect, EffectType, School
from lib.dsl.dungeon_kit import kit_raw
from lib.dsl.registry import pot_text, procs_on, scripted_by, spell
from lib.mystic_enchants_w2 import astral_bomber as P

ASTRAL = School.FIRE | School.ARCANE
FAMILY_DRUID = 7
STARFIRE_MASK = 0x4                 # SpellClassMask_1: Starfire 2912 and its cleave 200337
STARSURGE_MASK = 0x400000           # SpellClassMask_3: Starsurge 200333
ATTR0_NOT_SHAPESHIFTED = 0x10000    # Starfire's and Starsurge's
ATTR2_STARFIRE = 0x80000            # Starfire's AttributesEx2
SHAPESHIFT_MOONKIN = 0x40000000     # castable in Moonkin Form, as the originals
TARGET_UNIT_TARGET_ENEMY = 6
TARGET_DEST_TARGET_ENEMY = 53
TARGET_UNIT_DEST_AREA_ENEMY = 16
RANGE_ANY = 50000.0                 # script-cast on a unit: a spell without a range gets almost none
GCD_CATEGORY = 133
GCD_MS = 1500
VISUAL_STARFIRE = 1264
VISUAL_STARSURGE = 90018            # Starsurge's shipped missile (patch_druid_vfx_models.py)
SPEED_STARSURGE = 35.0
SPELL_LEVEL_STARFIRE = 20
SPELL_LEVEL_STARSURGE = 22
MAX_LEVEL = 80

PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG = 0x10000
PROC_SPELL_TYPE_DAMAGE = 1
PROC_SPELL_PHASE_HIT = 2
SCHOOL_MASK_FIRE = 4

astral_flare_cleave_226603 = spell(
    id=P.SPELL_ASTRAL_FLARE_CLEAVE, name='Astral Flare', school=ASTRAL, attributes=0, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_ANY,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, sp_potency=P.STARFIRE_CLEAVE_POTENCY, potency_kind='direct',
                    implicit_target_a=TARGET_DEST_TARGET_ENEMY, implicit_target_b=TARGET_UNIT_DEST_AREA_ENEMY,
                    radius_yards=float(P.CLEAVE_RADIUS))],
    spell_icon_id=P.ICON_FLARE,
    notes='Classless enchants W2, Astral Bomber: Astral Flare\'s cleave, cast by its hit (spell_custom_astral_flare). '
          'Starfire\'s cleave 200337 as Fire and Arcane: same potency, radius, targets, family and class bit. Counts '
          'as 200337 (helper), never as Starfire, so it triggers no Eclipse; triggered, so no proc row without '
          'TRIGGERED_CAN_PROC sees it. spell_dru_starfall_aoe drops the main target.',
    raw_overrides=kit_raw(
        'Causes {pot1} Fire and Arcane damage to the target.', instant=True, BaseLevel=SPELL_LEVEL_STARFIRE,
        SpellLevel=SPELL_LEVEL_STARFIRE, MaxLevel=MAX_LEVEL, DefenseType=1, ProcChance=101,
        MaxTargets=P.CLEAVE_TARGETS, SpellClassSet=FAMILY_DRUID, SpellClassMask_1=STARFIRE_MASK),
)
scripted_by(astral_flare_cleave_226603, 'spell_dru_starfall_aoe')

astral_flare_226601 = spell(
    id=P.SPELL_ASTRAL_FLARE, name='Astral Flare', school=ASTRAL, attributes=ATTR0_NOT_SHAPESHIFTED, cast_time_ms=2500,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=12, range_yards=30.0,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, sp_potency=P.STARFIRE_POTENCY, potency_kind='direct',
                    implicit_target_a=TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=P.ICON_FLARE,
    notes='Classless enchants W2, Astral Bomber: taught while the enchant is on; cast only while clause 1 is usable '
          '(spell_custom_astral_flare). Starfire 2912 as Fire and Arcane: same cast, cost, range, potency, flags, '
          'family and class bit, so it counts as Starfire for every Balance talent and the Eclipse row. Its hit '
          f'casts the cleave {P.SPELL_ASTRAL_FLARE_CLEAVE}. Its look is Starfire\'s, its icon its own.',
    raw_overrides=kit_raw(
        f'Causes {{pot1}} Fire and Arcane damage to the target and {pot_text(astral_flare_cleave_226603)} to up to '
        f'{P.CLEAVE_TARGETS} other enemies within {P.CLEAVE_RADIUS} yards of it.\n\nCounts as Starfire.',
        AttributesEx2=ATTR2_STARFIRE, BaseLevel=SPELL_LEVEL_STARFIRE, SpellLevel=SPELL_LEVEL_STARFIRE,
        MaxLevel=MAX_LEVEL, DefenseType=1, FacingCasterFlags=1, InterruptFlags=15, PreventionType=1, ProcChance=101,
        ShapeshiftMask=SHAPESHIFT_MOONKIN, SpellClassSet=FAMILY_DRUID, SpellClassMask_1=STARFIRE_MASK,
        SpellPriority=50, SpellVisualID_1=VISUAL_STARFIRE, StartRecoveryCategory=GCD_CATEGORY,
        StartRecoveryTime=GCD_MS),
)
scripted_by(astral_flare_226601, 'spell_custom_astral_flare')

astral_plasma_226602 = spell(
    id=P.SPELL_ASTRAL_PLASMA, name='Astral Plasma', school=ASTRAL, attributes=ATTR0_NOT_SHAPESHIFTED, cast_time_ms=0,
    cooldown_ms=P.PLASMA_COOLDOWN_MS, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=5, range_yards=30.0,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, sp_potency=P.STARSURGE_POTENCY, potency_kind='direct',
                    implicit_target_a=TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=P.ICON_PLASMA,
    notes='Classless enchants W2, Astral Bomber: taught while the enchant is on; cast only while clause 2 is usable '
          '(spell_custom_astral_plasma). Starsurge 200333 as Fire and Arcane: same cost, range, potency, flags, '
          'family and class bit, and its own 10 sec cooldown (its own id, no category). Bound to spell_dru_starsurge '
          'for the Starweaver and Moonfury capstones; Fury of Elune halves its running cooldown too '
          '(MysticEnchants::AstralBomber::OnFuryOfElune). Its look is Starsurge\'s, its icon its own.',
    raw_overrides=kit_raw(
        'Launches a surge of stellar fire at the target, dealing {pot1} Fire and Arcane damage.\n\n'
        'Counts as Starsurge.',
        instant=True, BaseLevel=SPELL_LEVEL_STARSURGE, SpellLevel=SPELL_LEVEL_STARSURGE, MaxLevel=MAX_LEVEL,
        DefenseType=1, FacingCasterFlags=1, PreventionType=1, ProcChance=101, ShapeshiftMask=SHAPESHIFT_MOONKIN,
        SpellClassSet=FAMILY_DRUID, SpellClassMask_3=STARSURGE_MASK, SpellVisualID_1=VISUAL_STARSURGE,
        Speed=SPEED_STARSURGE, StartRecoveryCategory=GCD_CATEGORY, StartRecoveryTime=GCD_MS),
)
scripted_by(astral_plasma_226602, 'spell_dru_starsurge')
scripted_by(astral_plasma_226602, 'spell_custom_astral_plasma')

for _added in P.ADDED_SPELLS:
    if _added.taught:
        kit.taught_spell_rows(_added, kit.LINE_DRUID_BALANCE)

astral_bomber_226600 = kit.enchant_aura(
    P.SPELL_ASTRAL_BOMBER_AURA, 'Astral Bomber',
    'Teaches you Astral Flare and Astral Plasma: Starfire and Starsurge that deal Fire and Arcane damage. They count '
    'as Starfire and Starsurge, and Astral Plasma has its own cooldown. Your Fireball and Fire Blast hits trigger '
    'Lunar Eclipse, which raises both.',
    icon=P.ICON_FLARE, school=School.FIRE,
    notes='Classless enchants W2, Astral Bomber: the slotted enchant aura (hidden, never saved).',
)

astral_bomber_lunar_226604 = kit.enchant_aura(
    P.SPELL_ASTRAL_BOMBER_LUNAR_AURA, 'Astral Bomber', 'Your Fireball and Fire Blast hits trigger Lunar Eclipse.',
    icon=P.ICON_FLARE, school=School.FIRE,
    notes='Classless enchants W2, Astral Bomber: clause 3\'s hidden aura. Its proc row is every direct Fire hit, '
          'family 0 (a mage spell never reaches the Eclipse row -48516, which is family 7); '
          'spell_custom_astral_bomber_lunar keeps Fireball 133 and Fire Blast 2136 and calls '
          'MysticEnchants::Eclipse::TryTrigger.',
    ProcTypeMask=PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG, ProcChance=100,
)
# Family 0 school Fire, phase HIT, damage, direct only (a Fireball tick never reaches it); triggered casts never proc
# (AttributesMask 0). Every other Fire spell that reaches it is dropped by the script's id check.
procs_on(astral_bomber_lunar_226604, PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG, school_mask=SCHOOL_MASK_FIRE,
         spell_type_mask=PROC_SPELL_TYPE_DAMAGE, spell_phase_mask=PROC_SPELL_PHASE_HIT, chance=100)
scripted_by(astral_bomber_lunar_226604, 'spell_custom_astral_bomber_lunar')
