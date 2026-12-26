"""
Classless enchants W3, Righteous Flames: the spells
(`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md` section 4, Righteous Flames). Ids, numbers and
definitions: `lib/mystic_enchants_w3/righteous_flames.py`. Shared pieces: `lib/mystic_enchants_kit.py`. Scripts:
`src/server/scripts/Custom/custom_enchant_righteous_flames.cpp`.

- 226800: the hidden aura of the slotted enchant. Its `spell_proc` row is every finished spell cast of a Fire or Holy
  spell (family 0, phase CAST, positive or negative magic: Rain of Fire's cast may count as positive). The script keeps
  the mage and warlock Fire spells with a base cast time (`RighteousFlames::IsFireBuilder`: a proc that made one instant
  still counts) and Holy Fire (`MysticEnchants::OriginalOf`). A Fire spell adds 1 sec to the caster's Holy Fire on its
  target (no cap) and a stack of 226801; Holy Fire at 5 stacks spends them for 226802. Triggered casts never proc.
  Its removal takes 226801 away.
- 226801 Righteous Flames: the visible stacks, up to 5 for 15 sec.
- 226802 Righteous Blaze: the spend, 80% of spell power as Fire + Holy damage (school mask 6, so both schools' bonuses
  count; crit reads Holy's), cast at the Holy Fire's target and up to 5 enemies within 8 yd of it. Family 0 (no Priest
  modifier reaches it), suppresses the caster's procs, so it feeds no engine.
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import kit_raw
from lib.dsl.registry import custom_attr, pot_text, procs_on, scripted_by, spell
from lib.mystic_enchants_w3 import righteous_flames as P

PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_POS = 0x4000
PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG = 0x10000
PROC_SPELL_PHASE_CAST = 0x1
PROC_HIT_NORMAL = 0x1
PROC_HIT_CRITICAL = 0x2
SCHOOL_MASK_FIRE_HOLY = 0x4 | 0x2
TARGET_UNIT_TARGET_ENEMY = 6
RANGE_ANY = 50000.0             # script-cast on a unit up to 8 yd past the target: a spell without a range gets none
ATTR2_IGNORE_LINE_OF_SIGHT = 0x4    # the script already checked line of sight from the Holy Fire's target

VISUAL_HOLY_FIRE = 3400         # Holy Fire 14914's: the holy flame burst on the target

righteous_blaze_226802 = spell(
    id=P.SPELL_RIGHTEOUS_BLAZE, name='Righteous Blaze', school=School.FIRE | School.HOLY, cast_time_ms=0,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_ANY,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, sp_potency=P.BLAZE_POTENCY, potency_kind='direct',
                    implicit_target_a=TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=P.ICON_HOLY_FIRE,
    notes='Classless enchants W3, Righteous Flames: the spend of 5 stacks by a Holy Fire cast, at its target and up to '
          '5 enemies within 8 yd of it (spell_custom_righteous_flames_enchant). 80% of spell power, Fire + Holy: both '
          'schools\' bonuses count, crit reads Holy\'s. Family 0; suppresses the caster\'s procs.',
    raw_overrides=kit_raw(
        'Deals {pot1} Fire and Holy damage.', instant=True, AttributesEx=kit.ATTR1_NO_THREAT,
        AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS, DefenseType=1,
        ProcChance=101, SpellLevel=P.SPELL_LEVEL_HOLY_FIRE, SpellVisualID_1=VISUAL_HOLY_FIRE),
)

_BLAZE = pot_text(righteous_blaze_226802)
_BLAZE_AVG = pot_text(righteous_blaze_226802, variant='avg')

righteous_flames_226801 = spell(
    id=P.SPELL_RIGHTEOUS_FLAMES_BUFF, name='Righteous Flames', school=School.HOLY, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=P.STACK_DURATION_S * 1000, effects=[kit.self_aura(AuraType.DUMMY, 0)], spell_icon_id=P.ICON,
    notes='Classless enchants W3, Righteous Flames: the stacks the Fire spells build (each adds one and refreshes the '
          'duration), up to 5. A Holy Fire cast at 5 spends them all. Not saved, and removed with the enchant aura.',
    raw_overrides=kit_raw(
        'Your next Holy Fire at 5 stacks unleashes Righteous Blaze.',
        f'At {P.MAX_STACKS} stacks, your next Holy Fire also deals {_BLAZE} Fire and Holy damage to its target and up '
        f'to {P.BLAZE_EXTRA_TARGETS} enemies within {P.BLAZE_RADIUS} yards of it.', instant=True,
        CumulativeAura=P.MAX_STACKS, AttributesEx=kit.ATTR1_NO_THREAT, AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS),
)
custom_attr(righteous_flames_226801, kit.ATTR0_CU_AURA_CANNOT_BE_SAVED)

righteous_flames_226800 = kit.enchant_aura(
    P.SPELL_RIGHTEOUS_FLAMES_AURA, 'Righteous Flames',
    P.RIGHTEOUS_FLAMES_TEXT.replace('deal Fire and Holy damage', f'deal {_BLAZE_AVG} Fire and Holy damage'),
    icon=P.ICON, school=School.HOLY,
    notes='Classless enchants W3, Righteous Flames: the slotted enchant aura (hidden, never saved). Procs on every '
          'finished Fire or Holy spell cast; the script keeps the Fire builders and Holy Fire. Its removal takes '
          'the stacks away.',
    ProcTypeMask=PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG | PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_POS, ProcChance=100,
)
# Family 0: the builders are Mage, Warlock and taught (Fuego, family 0) spells and Holy Fire a Priest one; the script
# checks them. School Fire or Holy (a bit in common: Chaos Bolt and Hand of Gul'dan carry Fire). Both magic flags: a
# ground spell's cast (Rain of Fire) may count as positive. The CAST phase always carries the normal-hit bit. Triggered
# casts never proc (AttributesMask 0), the blaze included.
procs_on(righteous_flames_226800, PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG | PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_POS,
         school_mask=SCHOOL_MASK_FIRE_HOLY, spell_phase_mask=PROC_SPELL_PHASE_CAST,
         hit_mask=PROC_HIT_NORMAL | PROC_HIT_CRITICAL, chance=100)
scripted_by(righteous_flames_226800, 'spell_custom_righteous_flames_enchant')
