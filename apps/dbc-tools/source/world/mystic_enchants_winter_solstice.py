"""
Classless enchants W2, Winter Solstice: the spells
(`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md` section 4, Winter Solstice). Ids, numbers and
definitions: `lib/mystic_enchants_w2/winter_solstice.py`. Shared pieces: `lib/mystic_enchants_kit.py`. Scripts:
`src/server/scripts/Custom/custom_enchant_winter_solstice.cpp`.

- 226640: the hidden aura of the slotted enchant. Its `spell_proc` row is every direct spell hit (family 0, so a twin
  of any family reaches it); the script keeps Frostbolt and Ice Lance (they add a Winter Sky stack) and Starsurge (it
  spends them), each through `MysticEnchants::OriginalOf`, so Astral Plasma counts as Starsurge. Its removal takes
  Winter Sky away.
- 226641 Winter Sky: the visible stacks, up to 5 for 15 sec. Not saved.
- 226642 Comet: 30% Frost + Arcane per stack to Starsurge's target and 15% per stack to the other enemies within 8
  yards of it, splash targets (Engagement) only. Family 0, triggered, and it suppresses the caster's procs: it never adds a
  stack, spends Fingers of Frost or feeds another engine.
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import kit_raw
from lib.dsl.registry import custom_attr, pot_text, procs_on, scripted_by, spell
from lib.mystic_enchants_w2 import winter_solstice as P

PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG = 0x10000     # direct hits only; DoT ticks are 0x40000
PROC_SPELL_TYPE_DAMAGE = 1
PROC_SPELL_PHASE_HIT = 2
TARGET_UNIT_TARGET_ENEMY = 6
TARGET_UNIT_DEST_AREA_ENEMY = 16
TARGET_DEST_TARGET_ENEMY = 53
RANGE_ANY = 50000.0                 # script-cast on a unit: a spell without a range gets almost none
SPELL_LEVEL_STARSURGE = 22          # Starsurge's

COMET_SCHOOL = School.FROST | School.ARCANE
VISUAL_COMET = 11040                # Starfall's star 50288: a star falls on the target

comet_226642 = spell(
    id=P.SPELL_COMET, name='Comet', school=COMET_SCHOOL, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=RANGE_ANY,
    effects=[
        Effect(type=EffectType.SCHOOL_DAMAGE, sp_potency=P.COMET_POTENCY_PER_STACK, potency_kind='direct',
               implicit_target_a=TARGET_UNIT_TARGET_ENEMY),
        Effect(type=EffectType.SCHOOL_DAMAGE, sp_potency=P.SPLASH_POTENCY_PER_STACK, potency_kind='direct',
               implicit_target_a=TARGET_DEST_TARGET_ENEMY, implicit_target_b=TARGET_UNIT_DEST_AREA_ENEMY,
               radius_yards=float(P.SPLASH_RADIUS)),
        Effect(type=EffectType.DUMMY, base_points=1, die_sides=0, implicit_target_a=TARGET_UNIT_TARGET_ENEMY),
    ],
    spell_icon_id=P.ICON_COMET,
    notes='Classless enchants W2, Winter Solstice: called down on Starsurge\'s target by '
          'spell_custom_winter_solstice_aura. EFFECT_0 and EFFECT_1 are one stack\'s damage (to the target; to the '
          'other enemies within 8 yards of it); EFFECT_2 carries the stacks spent (a cast value), and '
          'spell_custom_winter_solstice_comet multiplies by it, keeps the target out of EFFECT_1 and keeps only '
          'splash targets (Engagement). Class set 0, triggered, SUPPRESS_CASTER_PROCS: no Mage or Druid '
          'modifier, Fingers of Frost spend or engine sees it. Never icon 186. Not an added spell.',
    raw_overrides=kit_raw(
        'Calls down a Comet, dealing {pot1} Frost and Arcane damage to the target and {pot2} Frost and Arcane damage '
        f'to other enemies within {P.SPLASH_RADIUS} yards for each stack of Winter Sky consumed.', instant=True,
        AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS, DefenseType=1, ProcChance=101,
        SpellLevel=SPELL_LEVEL_STARSURGE, SpellVisualID_1=VISUAL_COMET),
)
scripted_by(comet_226642, 'spell_custom_winter_solstice_comet')

_COMET_DAMAGE = pot_text(comet_226642, effect=1, variant='avg')

winter_sky_226641 = spell(
    id=P.SPELL_WINTER_SKY, name='Winter Sky', school=School.FROST, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=P.STACK_DURATION_S * 1000, effects=[kit.self_aura(AuraType.DUMMY, 0)],
    spell_icon_id=P.ICON_WINTER_SKY,
    notes='Classless enchants W2, Winter Sky: the visible stacks, one per Frostbolt or Ice Lance hit, up to 5; a new '
          'stack refreshes the duration. A Starsurge hit consumes all of them for the Comet. Not saved, and removed '
          'with the enchant aura.',
    raw_overrides=kit_raw(
        'Your next Starsurge calls down a Comet.',
        f'Your next Starsurge calls down a Comet for {_COMET_DAMAGE} Frost and Arcane damage per stack.',
        instant=True, CumulativeAura=P.MAX_STACKS, AttributesEx=kit.ATTR1_NO_THREAT,
        AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS),
)
custom_attr(winter_sky_226641, kit.ATTR0_CU_AURA_CANNOT_BE_SAVED)

winter_solstice_226640 = kit.enchant_aura(
    P.SPELL_WINTER_SOLSTICE_AURA, 'Winter Solstice',
    f'Frostbolt and Ice Lance hits grant Winter Sky for ${P.SPELL_WINTER_SKY}d, stacking up to {P.MAX_STACKS} times. '
    'Starsurge consumes every stack when it hits to call down a Comet, dealing '
    f'{_COMET_DAMAGE} Frost and Arcane damage per stack to the target and half as much to other enemies within '
    f'{P.SPLASH_RADIUS} yards. The Comet also grants a charge of Fingers of Frost for every {P.STACKS_PER_CHARGE} '
    f'stacks, up to {P.MAX_FINGERS_CHARGES} charges.',
    icon=P.ICON_COMET, school=School.FROST,
    notes='Classless enchants W2, Winter Solstice: the slotted enchant aura (hidden, never saved). Its proc row is '
          'every direct spell hit; spell_custom_winter_solstice_aura keeps OriginalOf Frostbolt, Ice Lance (a stack) '
          'and Starsurge (the spend). Its removal takes Winter Sky away.',
    ProcTypeMask=PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG, ProcChance=100,
)
# Family 0 and no school: Frostbolt and Ice Lance (Mage), Starsurge (Druid) and any twin of them, whatever its family,
# reach CheckProc, which keeps the three by OriginalOf. Phase HIT: a miss neither stacks nor spends. Triggered casts
# never proc (no TRIGGERED_CAN_PROC), so the Comet and any copy are left out.
procs_on(winter_solstice_226640, PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG, spell_type_mask=PROC_SPELL_TYPE_DAMAGE,
         spell_phase_mask=PROC_SPELL_PHASE_HIT, chance=100)
scripted_by(winter_solstice_226640, 'spell_custom_winter_solstice_aura')
