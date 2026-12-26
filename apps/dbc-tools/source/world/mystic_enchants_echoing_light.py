"""
Classless enchants W3, Surging Echoes (stem echoing_light): the spells
(`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md` section 5, Smite Priest x Elemental). Ids,
numbers and definitions: `lib/mystic_enchants_w3/echoing_light.py`. Shared pieces: `lib/mystic_enchants_kit.py`.
Scripts: `src/server/scripts/Custom/custom_enchant_echoing_light.cpp`.

- 226840: the hidden aura of the slotted enchant. No spell of its own: clause 1 casts the stock Surge of Light buff
  33151 from its own proc on a Lightning Overload copy's critical hit (EchoingLight::OnOverloadCrit), clause 2 adds
  Echo through Shaman::AddEcho from a second script on Smite 585.
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import School
from lib.dsl.registry import procs_on, scripted_by
from lib.mystic_enchants_w3 import echoing_light as P

PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG = 0x10000
PROC_SPELL_TYPE_DAMAGE = 0x1
PROC_SPELL_PHASE_HIT = 0x2
PROC_HIT_CRITICAL = 0x2
PROC_ATTR_TRIGGERED_CAN_PROC = 0x2      # the overload copies are triggered casts

echoing_light_226840 = kit.enchant_aura(
    P.SPELL_ECHOING_LIGHT_AURA, P.NAME, f'{P.CLAUSE_SURGE_TEXT} {P.CLAUSE_ECHO_TEXT}', icon=P.ICON,
    school=School.HOLY,
    notes='Classless enchants W3, Surging Echoes: the slotted enchant aura (hidden, never saved). Clause 1: its proc '
          'row fires on a critical harmful spell hit, triggered casts included; spell_custom_echoing_light_enchant '
          'keeps only the Lightning Overload copies 202591-202593 and rolls Surge of Light\'s own chance for the rank '
          'held (the talent procs only on spell crits). Clause 2: spell_custom_echoing_light_smite on Smite.',
    ProcTypeMask=PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG, ProcChance=100,
)
# Family 0: the copies are shaman spells and the player may be any class (Shaman::IsOverloadCopy in the script). Only
# critical hits, and triggered casts may proc, since every copy is one.
procs_on(echoing_light_226840, PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG, spell_type_mask=PROC_SPELL_TYPE_DAMAGE,
         spell_phase_mask=PROC_SPELL_PHASE_HIT, hit_mask=PROC_HIT_CRITICAL,
         attributes_mask=PROC_ATTR_TRIGGERED_CAN_PROC, chance=100)
scripted_by(echoing_light_226840, 'spell_custom_echoing_light_enchant')

# Smite: a third binding beside spell_pri_holy_word_engine and spell_pri_surge_of_light_consume. It records the buff
# at BeforeCast as the consume does, so the order of the two AfterCasts does not matter.
scripted_by(P.SMITE, 'spell_custom_echoing_light_smite')
