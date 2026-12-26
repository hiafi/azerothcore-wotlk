"""
Classless enchants W2, Splintering Ice (the Ice Lance amplifier; working name): the spells
(`.agents/plans/classless-fusions/classless-fusions.AMPLIFIERS.md` section 3b (Ice Lance)). Ids, numbers and
definitions: `lib/mystic_enchants_w2/amp_ice_lance.py`. Shared pieces: `lib/mystic_enchants_kit.py`. Scripts:
`src/server/scripts/Custom/custom_enchant_amp_ice_lance.cpp`.

- 226980: the hidden aura of the slotted enchant. Its `spell_proc` row is every landed harmful spell hit (family 0,
  phase HIT, normal or crit); the script takes Ice Lance and any spell that counts as it (`MysticEnchants::OriginalOf`)
  and launches the splinter at the nearest other enemy within 8 yards of the Lance's target that is in combat with the
  caster. Triggered casts never proc, so the splinter never splinters.
- 226981 Splintering Ice: the copy, half an Ice Lance's potency. Family 0, so no Mage class-mask modifier, Fingers of
  Frost spend (row 74396 is family 3) or icon-186 triple reaches it; it suppresses the caster's procs, so it feeds no
  engine. Its script triples it (x4 with the Glyph of Ice Lance rule) when its own target is Frozen: a real freeze or
  the caster's Shattering Cold, never the caster's Fingers of Frost charge.
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import Effect, EffectType, School
from lib.dsl.dungeon_kit import kit_raw
from lib.dsl.registry import procs_on, scripted_by, spell
from lib.mystic_enchants_w2 import amp_ice_lance as P

PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG = 0x10000
PROC_SPELL_TYPE_DAMAGE = 0x1
PROC_SPELL_PHASE_HIT = 0x2
PROC_HIT_NORMAL = 0x1
PROC_HIT_CRITICAL = 0x2
TARGET_UNIT_TARGET_ENEMY = 6
RANGE_ANY = 50000.0                 # script-cast on a unit up to 8 yd past the Lance's target
SPELL_LEVEL_ICE_LANCE = 15          # Ice Lance's
VISUAL_ICE_LANCE = 7906             # Ice Lance 30455's missile
ICE_LANCE_SPEED = 38.0              # 30455's

splinter_226981 = spell(
    id=P.SPELL_SPLINTER, name='Splintering Ice', school=School.FROST, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_ANY,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, sp_potency=P.SPLINTER_POTENCY, potency_kind='direct',
                    implicit_target_a=TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=P.ICON,
    notes='Classless enchants W2, Splintering Ice: the copy an Ice Lance launches at a second enemy '
          '(spell_custom_amp_ice_lance_enchant). Its script sets its damage to 50% of the Lance\'s hit before crit, '
          'without the Lance\'s own triple (passed in effect 2\'s value); the potency, half Ice Lance\'s, is only the '
          'fallback and the tooltip number. Class set 0: no Mage modifier, Fingers of Frost spend or icon-186 triple '
          'reaches it; spell_custom_amp_ice_lance_splinter triples it on its own Frozen target. Suppresses the '
          'caster\'s procs. Not a helper of Ice Lance (OriginalOf stays its own id).',
    raw_overrides=kit_raw(
        'Launches a splinter of ice at the enemy, dealing {pot1} Frost damage. Causes triple damage against Frozen '
        'targets.', instant=True, AttributesEx=kit.ATTR1_NO_THREAT, AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS,
        DefenseType=1, ProcChance=101, Speed=ICE_LANCE_SPEED, SpellLevel=SPELL_LEVEL_ICE_LANCE,
        SpellVisualID_1=VISUAL_ICE_LANCE),
)
scripted_by(splinter_226981, 'spell_custom_amp_ice_lance_splinter')

amp_ice_lance_226980 = kit.enchant_aura(
    P.SPELL_AMP_ICE_LANCE_AURA, 'Splintering Ice',
    f'Your Ice Lance also launches a splinter at the nearest other enemy within {P.SPLINTER_RADIUS} yards of its '
    f'target, dealing {P.COPY_PCT}% of the Lance\'s damage as Frost damage, tripled if that enemy is Frozen. The '
    'splinter does not use Fingers of Frost.',
    icon=P.ICON, school=School.FROST,
    notes='Classless enchants W2, Splintering Ice: the slotted enchant aura (hidden, never saved). Procs on every '
          'landed harmful spell hit; the script keeps Ice Lance (OriginalOf 30455).',
    ProcTypeMask=PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG, ProcChance=100,
)
# Family 0: a spell that counts as Ice Lance may be of any family; the script checks OriginalOf. Triggered casts never
# proc (AttributesMask 0), the splinter included.
procs_on(amp_ice_lance_226980, PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG, spell_type_mask=PROC_SPELL_TYPE_DAMAGE,
         spell_phase_mask=PROC_SPELL_PHASE_HIT, hit_mask=PROC_HIT_NORMAL | PROC_HIT_CRITICAL, chance=100)
scripted_by(amp_ice_lance_226980, 'spell_custom_amp_ice_lance_enchant')
# Ice Lance itself (second binding beside spell_mage_ice_lance): notes the Lance's hit for the splinter's damage.
scripted_by(P.ICE_LANCE, 'spell_custom_amp_ice_lance_lance')
