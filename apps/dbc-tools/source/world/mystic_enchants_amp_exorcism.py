"""
Classless enchants W3, Purging Fire (the Exorcism amplifier; working name): the spells
(`.agents/plans/classless-fusions/classless-fusions.AMPLIFIERS.md` section 3c (Exorcism)). Ids, numbers and definitions:
`lib/mystic_enchants_w3/amp_exorcism.py`. Shared pieces: `lib/mystic_enchants_kit.py`. Scripts:
`src/server/scripts/Custom/custom_enchant_amp_exorcism.cpp`.

- 227020: the hidden aura of the slotted enchant. Its `spell_proc` row fires once per harmful cast (family 0, phase
  CAST, normal or crit); the script grants 227021 on Holy Fire (or a spell that counts as it,
  `MysticEnchants::OriginalOf`) and removes it on Exorcism (or a spell that counts as it). Triggered casts never proc.
- 227021 Purging Fire: visible, 15 s, never saved. SPELLMOD_CASTING_TIME -100% on Exorcism's bit (family 10, dword 1
  0x2: carried only by Exorcism's ranks and one NPC spell, census W3-B section 4), the shape of Art of War 59578.
  No charges: the next Exorcism cast removes it in C++ whether or not its modifier was the one applied (with Art of War
  also up only the first -100% applies, `Player::ApplySpellMod`).
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import RANGE_SELF, AuraType, School, SpellModOp
from lib.dsl.dungeon_kit import kit_raw
from lib.dsl.registry import custom_attr, procs_on, scripted_by, spell
from lib.mystic_enchants_w3 import amp_exorcism as P

FAMILY_PALADIN = 10
# EffectSpellClassMaskA_2 (effect 1, dword 1): Exorcism 879 and its old ranks; Art of War 59578 uses the same bit.
EXORCISM_MASK_D1 = 0x2
PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG = 0x10000
PROC_SPELL_PHASE_CAST = 0x1
PROC_HIT_NORMAL = 0x1
PROC_HIT_CRITICAL = 0x2
INSTANT_PCT = 100
BUFF_TEXT = 'Your next Exorcism is instant.'

amp_exorcism_227020 = kit.enchant_aura(
    P.SPELL_AMP_EXORCISM_AURA, 'Purging Fire', P.PURGING_FIRE_TEXT, icon=P.ICON, school=School.HOLY,
    notes='Classless enchants W3, Purging Fire: the slotted enchant aura (hidden, never saved), which grants the buff '
          'on Holy Fire and removes it on Exorcism.',
    ProcTypeMask=PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG, ProcChance=100,
)
# Family 0 and no school: a spell that counts as Holy Fire or Exorcism may be of any family; the script checks
# OriginalOf. Phase CAST: once per cast, after the cast time was read; triggered casts never proc.
procs_on(amp_exorcism_227020, PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG, spell_phase_mask=PROC_SPELL_PHASE_CAST,
         hit_mask=PROC_HIT_NORMAL | PROC_HIT_CRITICAL, chance=100)
scripted_by(amp_exorcism_227020, 'spell_custom_amp_exorcism_enchant')

amp_exorcism_buff_227021 = spell(
    id=P.SPELL_AMP_EXORCISM_BUFF, name='Purging Fire', school=School.HOLY, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=P.BUFF_DURATION_S * 1000,
    effects=[kit.self_aura(AuraType.ADD_PCT_MODIFIER, -INSTANT_PCT, misc_value=int(SpellModOp.CASTING_TIME))],
    spell_icon_id=P.ICON,
    notes='Classless enchants W3, Purging Fire: the buff. 15 s, visible, never saved, gone on death. '
          'SPELLMOD_CASTING_TIME -100% on the Exorcism bit (family 10, EffectSpellClassMaskA_2 0x2). No charges and '
          'no spell_proc row: spell_custom_amp_exorcism_enchant removes it on the next Exorcism cast.',
    raw_overrides=kit_raw(BUFF_TEXT, BUFF_TEXT, instant=True, AttributesEx=kit.ATTR1_NO_THREAT,
                          AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS, SpellClassSet=FAMILY_PALADIN,
                          EffectSpellClassMaskA_2=EXORCISM_MASK_D1),
)
custom_attr(amp_exorcism_buff_227021, kit.ATTR0_CU_AURA_CANNOT_BE_SAVED)
