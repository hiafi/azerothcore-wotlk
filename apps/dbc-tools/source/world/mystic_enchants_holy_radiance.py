"""
Classless enchants W8, Holy Radiance: the spells
(`.agents/plans/classless-fusions/classless-fusions.TANK-HEALER-MAPPING.md` section 5, Holy Radiance (priest epic)).
Ids, numbers and definitions: `lib/mystic_enchants_w8/holy_radiance.py`. Shared pieces: `lib/mystic_enchants_kit.py`.
Scripts: `src/server/scripts/Custom/custom_enchant_holy_radiance.cpp`.

- 227880: the hidden aura of the slotted enchant. EFFECT_0 is Greater Heal's percent, EFFECT_1 Flash Heal's. Its
  `spell_proc` row is every direct Holy heal the priest lands, triggered ones too (Penance's bolts); the script keeps
  Greater Heal, Flash Heal and Penance's first heal bolt. Family 0 and no mask: the ids decide.
- 227881: the heal's name in the combat log (`MysticEnchants::AllyHeal::Heal`).
- 227882: clause 2's own hidden aura, Renew costs 30% less. Apart from 227880, so that one keeps family 0.
- Renew 139: a second aura script lists the allies the priest put it on.
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import AuraType, School, SpellModOp
from lib.dsl.registry import procs_on, scripted_by
from lib.mystic_enchants_w8 import holy_radiance as P

FAMILY_PRIEST = 6
RENEW_MASK = 0x40                   # SpellClassMask_1 (dword 0): among player spells only Renew
SCHOOL_MASK_HOLY = 2
PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_POS = 0x4000
PROC_SPELL_TYPE_HEAL = 2            # a heal that Spirit Shell turned into a shield is not one
PROC_SPELL_PHASE_HIT = 2
PROC_ATTR_TRIGGERED_CAN_PROC = 2    # Penance's bolts are triggered casts

holy_radiance_227880 = kit.enchant_aura(
    P.SPELL_HOLY_RADIANCE_AURA, 'Holy Radiance', f'{P.spread_text("$s1", "$s2")} {P.COST_TEXT} {P.PENANCE_TEXT}',
    effects=[kit.self_aura(AuraType.DUMMY, P.GREATER_HEAL_PCT), kit.self_aura(AuraType.DUMMY, P.FLASH_HEAL_PCT)],
    icon=P.ICON, school=School.HOLY,
    notes='Classless enchants W8, Holy Radiance: the slotted enchant aura (hidden, never saved). EFFECT_0 is the '
          'percent of a Greater Heal, EFFECT_1 of a Flash Heal, that every other ally with the priest\'s Renew is '
          'healed for [start]. Its proc also sees Penance\'s first heal bolt, which consumes Renew '
          '(spell_custom_holy_radiance).',
    ProcTypeMask=PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_POS, ProcChance=100,
)
procs_on(holy_radiance_227880, PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_POS, school_mask=SCHOOL_MASK_HOLY,
         spell_type_mask=PROC_SPELL_TYPE_HEAL, spell_phase_mask=PROC_SPELL_PHASE_HIT,
         attributes_mask=PROC_ATTR_TRIGGERED_CAN_PROC, chance=100)
scripted_by(holy_radiance_227880, 'spell_custom_holy_radiance')
scripted_by(P.RENEW, 'spell_custom_holy_radiance_renew')

holy_radiance_heal_227881 = kit.ally_heal(
    P.SPELL_HOLY_RADIANCE_HEAL, 'Holy Radiance', 'Healed by a Greater Heal, a Flash Heal or a consumed Renew.',
    icon=P.ICON,
    notes='Classless enchants W8, Holy Radiance: the name of its heals in the combat log. Never cast.',
)

holy_radiance_cost_227882 = kit.enchant_aura(
    P.SPELL_HOLY_RADIANCE_COST, 'Holy Radiance', P.COST_TEXT,
    effects=[kit.self_aura(AuraType.ADD_PCT_MODIFIER, -P.RENEW_COST_CUT_PCT, misc_value=int(SpellModOp.COST))],
    icon=P.ICON, school=School.HOLY,
    notes='Classless enchants W8, Holy Radiance: clause 2\'s aura (hidden, never saved). SPELLMOD_COST -30% on Renew '
          '(family 6, EffectSpellClassMaskA_1 0x40); adds to Mental Agility.',
    SpellClassSet=FAMILY_PRIEST, EffectSpellClassMaskA_1=RENEW_MASK,
)
