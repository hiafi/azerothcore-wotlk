"""
Classless enchants W9, Tidecaller: the spells
(`.agents/plans/classless-fusions/classless-fusions.TANK-HEALER-MAPPING.md` section 5, Tidecaller (shaman and druid
epic)). Ids, numbers and definitions: `lib/mystic_enchants_w9/tidecaller.py`. Shared pieces:
`lib/mystic_enchants_kit.py`. Scripts: `src/server/scripts/Custom/custom_enchant_tidecaller.cpp`. The Restoration
shaman's talent of the same name (202648) is another spell.

An aura has one `spell_proc` row, so each clause has its own aura.

- 228060: the hidden aura of the slotted enchant, and clause 1's row: the heals of Healing Rain's pulses.
- 228061: clause 2's hidden aura: 5% of the ticks of Nature heals over time (raised by Proc Chance as any proc).
- 228062: clause 3's hidden aura: Healing Wave's critical strikes.
- 228063: clause 4's hidden aura: Rejuvenation casts.
- 228064 Tidecaller's Boon (on allies) and 228065 Tidecaller's Gift (on the player): DUMMY stacks, read at each tick by
  `MysticEnchants::Tidecaller::ModifyTick`, so running heals over time gain at once.
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import kit_raw
from lib.dsl.registry import custom_attr, procs_on, scripted_by, spell
from lib.mystic_enchants_w9 import tidecaller as P

FAMILY_DRUID, FAMILY_SHAMAN = 7, 11
HEALING_RAIN_D2 = 0x200000          # SpellClassMask_3: the ground cast 202283 (heals nothing) and the pulse heal 202284
HEALING_WAVE_D0 = 0x40              # SpellClassMask_1: Healing Wave's ranks only
REJUVENATION_D0 = 0x10              # SpellClassMask_1: Rejuvenation; Germination 200568 shares it but is triggered
SCHOOL_MASK_NATURE = 8
PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_POS = 0x4000
PROC_FLAG_DONE_PERIODIC = 0x40000
PROC_SPELL_TYPE_HEAL = 2
PROC_SPELL_PHASE_CAST, PROC_SPELL_PHASE_HIT = 1, 2
PROC_HIT_CRITICAL = 2
PROC_ATTR_TRIGGERED_CAN_PROC = 2    # the pulse heal is a triggered cast
ATTR3_DOT_STACKING_RULE = 0x80      # two players' Boons stay side by side


def _clause_aura(spell_id: int, text: str, script: str, proc_flags: int, chance: float, notes: str, **row):
    aura = kit.enchant_aura(spell_id, 'Tidecaller', text, icon=P.ICON, school=School.NATURE,
                            notes=f'Classless enchants W9, Tidecaller: {notes}', ProcTypeMask=proc_flags,
                            ProcChance=int(chance))
    procs_on(aura, proc_flags, chance=chance, **row)
    scripted_by(aura, script)
    return aura


tidecaller_228060 = _clause_aura(
    P.SPELL_TIDECALLER_AURA, f'{P.BOON_TEXT} {P.EXTEND_TEXT} {P.GIFT_TEXT} {P.WAVES_TEXT}', 'spell_custom_tidecaller',
    PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_POS, 100,
    'the slotted enchant aura (hidden, never saved) and clause 1: each heal of a Healing Rain pulse grants the ally a '
    'stack of 228064.',
    family_name=FAMILY_SHAMAN, family_mask=(0, 0, HEALING_RAIN_D2), spell_type_mask=PROC_SPELL_TYPE_HEAL,
    spell_phase_mask=PROC_SPELL_PHASE_HIT, attributes_mask=PROC_ATTR_TRIGGERED_CAN_PROC,
)

# Family 0: shaman and druid heals over time both. The script asks Heal::IsNaturePeriodicHeal, which leaves items out.
tidecaller_ticks_228061 = _clause_aura(
    P.SPELL_TIDECALLER_TICKS, P.EXTEND_TEXT, 'spell_custom_tidecaller_ticks', PROC_FLAG_DONE_PERIODIC,
    P.EXTEND_CHANCE_PCT,
    "clause 2's hidden aura: a tick of a Nature heal over time adds 1 sec to the player's Healing Rain "
    '(MysticEnchants::NatureHeal::ExtendHealingRain).',
    school_mask=SCHOOL_MASK_NATURE, spell_type_mask=PROC_SPELL_TYPE_HEAL, spell_phase_mask=PROC_SPELL_PHASE_HIT,
)

tidecaller_wave_228062 = _clause_aura(
    P.SPELL_TIDECALLER_WAVE, P.GIFT_TEXT, 'spell_custom_tidecaller_wave', PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_POS, 100,
    "clause 3's hidden aura: a critical Healing Wave grants a stack of 228065. Its removal takes the stacks away.",
    family_name=FAMILY_SHAMAN, family_mask=(HEALING_WAVE_D0, 0, 0), spell_type_mask=PROC_SPELL_TYPE_HEAL,
    spell_phase_mask=PROC_SPELL_PHASE_HIT, hit_mask=PROC_HIT_CRITICAL,
)

tidecaller_rejuvenation_228063 = _clause_aura(
    P.SPELL_TIDECALLER_REJUVENATION, P.WAVES_TEXT, 'spell_custom_tidecaller_rejuvenation',
    PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_POS, 100,
    "clause 4's hidden aura: each Rejuvenation cast grants a charge of Tidal Waves (Shaman::GrantTidalWaves). Its "
    'removal takes Tidal Waves from a player without the talent.',
    family_name=FAMILY_DRUID, family_mask=(REJUVENATION_D0, 0, 0), spell_phase_mask=PROC_SPELL_PHASE_CAST,
)


def _stacks(spell_id: int, name: str, effect: Effect, range_yards: float, duration_s: int, stacks: int, icon: int,
            text: str, notes: str, **raw):
    buff = spell(
        id=spell_id, name=name, school=School.NATURE, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
        mana_cost=0, mana_cost_pct=0, range_yards=range_yards, duration_ms=duration_s * 1000, effects=[effect],
        spell_icon_id=icon,
        notes=f'Classless enchants W9, Tidecaller: {notes} A DUMMY read at each tick, never also a healing modifier. '
              'Family 0, no class mask, each new stack refreshes it.',
        raw_overrides=kit_raw(text, text, instant=True, AttributesEx=kit.ATTR1_NO_THREAT, CumulativeAura=stacks, **raw),
    )
    custom_attr(buff, kit.ATTR0_CU_AURA_CANNOT_BE_SAVED)
    return buff


tidecallers_boon_228064 = _stacks(
    P.SPELL_TIDECALLERS_BOON, "Tidecaller's Boon",
    Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=P.BOON_PCT - 1,
           implicit_target_a=kit.TARGET_UNIT_TARGET_ALLY),
    kit.RANGE_ANY, P.BOON_DURATION_S, P.BOON_STACKS, P.ICON_BOON,
    "Healing taken from the caster's Nature heals over time increased by $s1% per stack.",
    'on each ally a Healing Rain pulse heals. Per caster (DOT_STACKING_RULE).',
    AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS | ATTR3_DOT_STACKING_RULE,
)

tidecallers_gift_228065 = _stacks(
    P.SPELL_TIDECALLERS_GIFT, "Tidecaller's Gift", kit.self_aura(AuraType.DUMMY, P.GIFT_PCT), RANGE_SELF,
    P.GIFT_DURATION_S, P.GIFT_STACKS, P.ICON_GIFT,
    'Healing done by your Nature heals over time increased by $s1% per stack.',
    'on the player, from Healing Wave critical strikes.',
    AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS,
)
