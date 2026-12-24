"""
Classless enchants P1, Atonement: the spells (`.agents/plans/classless-fusions/classless-fusions.PILOT-MAPPING.md`).
Ids, numbers and definitions: `lib/mystic_enchants_p1/atonement.py`. Shared pieces: `lib/mystic_enchants_kit.py`.

- 226380 Atonement, the enchant aura (hidden, never saved). EFFECT_0 DUMMY = the heal percent, EFFECT_1 DUMMY = the
  allies healed in full. Its spell_proc row lets the damage of Smite, Holy Fire (hit and damage over time) and Penance's
  damage bolt through; `spell_custom_atonement` heals the allies with Grace, and on removal trims Grace to one target.
  Grace's one-target limit is lifted in `Unit::_AddAura` (`MysticEnchants::Atonement::LiftsGraceLimit`), not in Grace's
  data, so a priest without the enchant keeps it.
- 226381 the heal's name, icon and school in the combat log. The script heals through `Unit::HealBySpell`, so this spell
  is never cast. Class set 0 and DefenseType 0: no class modifier, no spell power, no critical strike.
- `spell_custom_atonement_grace` on Renew, Prayer of Healing and Circle of Healing: a real cast rolls the Grace talent
  on each target. It does nothing without the enchant.
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import kit_raw
from lib.dsl.registry import procs_on, scripted_by, spell
from lib.mystic_enchants_p1 import atonement as P

SPELLFAMILY_PRIEST = 6
PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG = 0x00010000
PROC_FLAG_DONE_PERIODIC = 0x00040000
PROC_SPELL_TYPE_DAMAGE = 0x1
PROC_SPELL_PHASE_HIT = 0x2
PROC_ATTR_TRIGGERED_CAN_PROC = 0x2      # Penance's bolts are triggered casts

SMITE_BIT, HOLY_FIRE_BIT = 0x80, 0x100000   # SpellClassMask_1
PENANCE_DAMAGE_BIT = 0x8000                 # SpellClassMask_2
PROC_FLAGS = PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG | PROC_FLAG_DONE_PERIODIC

TARGET_UNIT_TARGET_ALLY = 21

atonement_226380 = kit.enchant_aura(
    P.SPELL_ATONEMENT_AURA, 'Atonement', f'{P.GRACE_TEXT} {P.heal_text("$s1", "$s2")}', school=School.HOLY,
    icon=P.ICON_ATONEMENT,
    effects=[kit.self_aura(AuraType.DUMMY, P.HEAL_PCT), kit.self_aura(AuraType.DUMMY, P.FULL_ALLIES)],
    ProcTypeMask=PROC_FLAGS, ProcChance=100,
    notes='Classless enchants P1, Atonement: the slotted enchant aura (hidden, never saved). EFFECT_0 DUMMY = heal '
          'percent, EFFECT_1 DUMMY = allies healed in full, both read by spell_custom_atonement.',
)
procs_on(atonement_226380, proc_flags=PROC_FLAGS, family_name=SPELLFAMILY_PRIEST,
         family_mask=(SMITE_BIT | HOLY_FIRE_BIT, PENANCE_DAMAGE_BIT, 0), spell_type_mask=PROC_SPELL_TYPE_DAMAGE,
         spell_phase_mask=PROC_SPELL_PHASE_HIT, attributes_mask=PROC_ATTR_TRIGGERED_CAN_PROC, chance=100)
scripted_by(atonement_226380, 'spell_custom_atonement')

atonement_heal_226381 = spell(
    id=P.SPELL_ATONEMENT_HEAL, name='Atonement', school=School.HOLY, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=float(P.HEAL_RANGE_YARDS), duration_ms=0,
    effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_TARGET_ALLY)],
    spell_icon_id=P.ICON_ATONEMENT,
    notes='Classless enchants P1, Atonement: the heal in the combat log. Never cast: spell_custom_atonement heals '
          'through Unit::HealBySpell (no procs, no critical strike), so the effect is an empty DUMMY and the amount is '
          'a percent of the damage dealt, not a potency.',
    raw_overrides=kit_raw('Healed by your damage.', instant=True),
)

for _spell in (P.RENEW, P.PRAYER_OF_HEALING, P.CIRCLE_OF_HEALING):
    scripted_by(_spell, 'spell_custom_atonement_grace')
