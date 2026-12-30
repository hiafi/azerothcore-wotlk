"""
Classless enchants W3, Legacy of the Arcanist: the spells
(`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md` section 5, Legacy of the Arcanist). Ids, numbers
and definitions: `lib/mystic_enchants_w3/legacy_of_the_arcanist.py`. Shared pieces: `lib/mystic_enchants_kit.py`.
Scripts: `src/server/scripts/Custom/custom_enchant_legacy_of_the_arcanist.cpp`.

- 226880: the hidden aura of the slotted enchant, and the proc: a family-0 row on every direct spell hit (no ticks, no
  triggered spells); spell_custom_legacy_of_the_arcanist_aura reads the hit's schools.
- 226881-226884 the Arcane, Fire, Frost and Nature Meteors: 40 potency to the target (EFFECT_0) and to up to 4 more
  enemies within 8 yards of it splash targets (Engagement) (EFFECT_1). Family 0, triggered, suppress caster procs.
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import Effect, EffectType, School
from lib.dsl.dungeon_kit import kit_raw
from lib.dsl.registry import pot_text, procs_on, scripted_by, spell
from lib.mystic_enchants_w3 import legacy_of_the_arcanist as P

PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG = 0x10000     # direct hits only; DoT ticks are 0x40000
PROC_SPELL_TYPE_DAMAGE = 1
PROC_SPELL_PHASE_HIT = 2
TARGET_UNIT_TARGET_ENEMY = 6
TARGET_UNIT_DEST_AREA_ENEMY = 16
TARGET_DEST_TARGET_ENEMY = 53
RANGE_ANY = 50000.0             # script-cast on a unit: a spell without a range gets almost none
SPELL_LEVEL = 1                 # any build can slot it

_SCHOOL_NAMES = {0x40: 'Arcane', 0x04: 'Fire', 0x10: 'Frost', 0x08: 'Nature'}


def _meteor(spell_id: int, name: str, school_mask: int, icon: int, visual: int):
    school_name = _SCHOOL_NAMES[school_mask]
    return spell(
        id=spell_id, name=name, school=School(school_mask), cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
        mana_cost=0, mana_cost_pct=0, range_yards=RANGE_ANY,
        effects=[
            Effect(type=EffectType.SCHOOL_DAMAGE, sp_potency=P.METEOR_POTENCY, potency_kind='direct',
                   implicit_target_a=TARGET_UNIT_TARGET_ENEMY),
            Effect(type=EffectType.SCHOOL_DAMAGE, sp_potency=P.METEOR_POTENCY, potency_kind='direct',
                   implicit_target_a=TARGET_DEST_TARGET_ENEMY, implicit_target_b=TARGET_UNIT_DEST_AREA_ENEMY,
                   radius_yards=float(P.METEOR_RADIUS)),
        ],
        spell_icon_id=icon,
        notes=f'Classless enchants W3, Legacy of the Arcanist: the {school_name} Meteor, called down on the target by '
              f'spell_custom_legacy_of_the_arcanist_aura (or the Arcane Missile script). {P.METEOR_POTENCY:g} potency '
              f'[start] to the target (EFFECT_0) and to up to {P.METEOR_NEARBY} more enemies within '
              f'{P.METEOR_RADIUS} yards of it that are splash targets (Engagement) (EFFECT_1, filtered by '
              'spell_custom_legacy_of_the_arcanist_meteor). Class set 0, triggered, SUPPRESS_CASTER_PROCS: no class '
              'modifier, Hot Streak, Eclipse or engine sees it, and it calls no Meteor. Stock look. Not an added '
              'spell.',
        raw_overrides=kit_raw(
            f'Calls down a Meteor, dealing {{pot1}} {school_name} damage to the target and up to {P.METEOR_NEARBY} '
            f'enemies within {P.METEOR_RADIUS} yards of it.', instant=True,
            AttributesEx=kit.ATTR1_NO_THREAT, AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS, DefenseType=1,
            ProcChance=101, SpellLevel=SPELL_LEVEL, SpellVisualID_1=visual),
    )


meteors = [_meteor(*meteor) for meteor in P.METEORS]
for _meteor_spell in meteors:
    scripted_by(_meteor_spell, 'spell_custom_legacy_of_the_arcanist_meteor')

legacy_of_the_arcanist_226880 = kit.enchant_aura(
    P.SPELL_LEGACY_OF_THE_ARCANIST_AURA, 'Legacy of the Arcanist',
    'Your Arcane, Fire, Frost and Nature spells call down a Meteor of their school on the target, dealing '
    f'{pot_text(meteors[0], variant="avg")} damage to it and up to {P.METEOR_NEARBY} enemies within '
    f'{P.METEOR_RADIUS} yards of it. Each school can call one Meteor every {P.LIMIT_S} sec.',
    icon=P.ICON_ENCHANT, school=School.FIRE,
    notes='Classless enchants W3, Legacy of the Arcanist: the slotted enchant aura (hidden, never saved). Its proc '
          'row is every direct spell hit; spell_custom_legacy_of_the_arcanist_aura calls a Meteor per school of the '
          'hit, each school limited to one per 8 sec per caster (EnchantLegacyOfTheArcanist.h).',
    ProcTypeMask=PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG, ProcChance=100,
)
# Family 0 and no school: any player spell reaches CheckProc, which reads the schools of the damage dealt. Phase HIT:
# a miss calls nothing. Triggered casts never proc (no TRIGGERED_CAN_PROC): copies, cleaves, the Meteors themselves.
procs_on(legacy_of_the_arcanist_226880, PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG,
         spell_type_mask=PROC_SPELL_TYPE_DAMAGE, spell_phase_mask=PROC_SPELL_PHASE_HIT, chance=100)
scripted_by(legacy_of_the_arcanist_226880, 'spell_custom_legacy_of_the_arcanist_aura')

# Arcane Missiles' missile: its hits are triggered by the player's own channel, so the row above never sees them.
# Another binding beside spell_custom_prophet_of_wrath_arcane (and any W3 one).
scripted_by(P.ARCANE_MISSILE, 'spell_custom_legacy_of_the_arcanist_missile')
