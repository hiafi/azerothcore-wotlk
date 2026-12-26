"""
Classless enchants W2, Prophet of Wrath: the spells
(`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md` section 4, Prophet of Wrath). Ids, numbers and
definitions: `lib/mystic_enchants_w2/prophet_of_wrath.py`. Shared pieces: `lib/mystic_enchants_kit.py`. Scripts:
`src/server/scripts/Custom/custom_enchant_prophet_of_wrath.cpp`.

- 226660: the hidden aura of the slotted enchant (clause 1). EFFECT_0 is the seconds each Smite or Holy Fire takes off
  Divine Illumination 31842's cooldown. Its `spell_proc` row fires once per finished harmful spell cast (family 0,
  phase CAST, hit or miss); the script keeps Smite and Holy Fire (`MysticEnchants::OriginalOf`) and cuts the cooldown
  by id, after the GCD when one is running (W1's `AmpLavaLash::CutCooldownPastGcd`, as Stoked Fire does). Divine
  Illumination shares its class bits with Lay on Hands, Divine Plea and others, so nothing here is a class mask.
- 226661: clause 2's hidden aura. It opens the window when it comes while Divine Illumination is up and closes it when
  it goes (unslot). No proc row.
- 226662 Prophet of Wrath: the window, a visible buff on the player only while their Divine Illumination is up and
  clause 2 is active. EFFECT_0 aura 163 misc Arcane | Holy +30% critical strike damage (spell damage of either school by
  its Spell.dbc school; Shadow Missiles, a Shadow spell, gets it through a hook in Unit::SpellCriticalDamageBonus).
  EFFECT_1 a 1 s periodic dummy that ends the buff when Divine Illumination or the clause is gone. Never saved; it
  keeps Divine Illumination's time.
- Scripts on stock spells: 31842 opens and closes the window with the buff; 30451, 7268 and 226322 deal Arcane or
  Shadow plus Holy damage in the window (school switched at the cast, the Holy-only percent bonuses added at the hit)
  and lengthen Divine Illumination.
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import RANGE_SELF, AuraType, School
from lib.dsl.dungeon_kit import kit_raw
from lib.dsl.registry import custom_attr, procs_on, scripted_by, spell
from lib.mystic_enchants_w2 import prophet_of_wrath as P

PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG = 0x10000
PROC_SPELL_PHASE_CAST = 0x1
PROC_HIT_NORMAL = 0x1
PROC_HIT_CRITICAL = 0x2
ATTR0_NO_AURA_CANCEL = 0x80000000
WINDOW_TICK_MS = 1000
DIVINE_ILLUMINATION_MS = 15000      # 31842's duration index 30106; the script sets the buff to Illumination's time

WINDOW_BUFF_TEXT = ('Your Arcane and Holy critical strikes deal $s1% more damage. Arcane Blast and Arcane Missiles '
                    'deal Arcane and Holy damage and lengthen Divine Illumination.')

prophet_of_wrath_226660 = kit.enchant_aura(
    P.SPELL_PROPHET_OF_WRATH_AURA, 'Prophet of Wrath',
    P.CUT_TEXT.replace(f'{P.COOLDOWN_CUT_S} sec', '$s1 sec') + ' ' +
    P.WINDOW_TEXT.replace(f'{P.CRIT_DAMAGE_PCT}%', f'${P.SPELL_PROPHET_OF_WRATH_WINDOW}s1%'),
    effects=[kit.self_aura(AuraType.DUMMY, P.COOLDOWN_CUT_S)], icon=P.ICON, school=School.HOLY,
    notes='Classless enchants W2, Prophet of Wrath: the slotted enchant aura (hidden, never saved). EFFECT_0 is the '
          'seconds each Smite or Holy Fire takes off Divine Illumination\'s cooldown.',
    ProcTypeMask=PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG, ProcChance=100,
)
# Family 0: Smite and Holy Fire are priest spells and Divine Illumination a paladin one; the script checks OriginalOf.
# The CAST phase always carries the normal-hit bit (crit added), so the mask takes every finished cast. Triggered casts
# never proc.
procs_on(prophet_of_wrath_226660, PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG, spell_phase_mask=PROC_SPELL_PHASE_CAST,
         hit_mask=PROC_HIT_NORMAL | PROC_HIT_CRITICAL, chance=100)
scripted_by(prophet_of_wrath_226660, 'spell_custom_prophet_of_wrath_cut')

prophet_of_wrath_window_226661 = kit.enchant_aura(
    P.SPELL_PROPHET_OF_WRATH_WINDOW_AURA, 'Prophet of Wrath',
    P.WINDOW_TEXT.replace(f'{P.CRIT_DAMAGE_PCT}%', f'${P.SPELL_PROPHET_OF_WRATH_WINDOW}s1%'),
    icon=P.ICON, school=School.HOLY,
    notes='Classless enchants W2, Prophet of Wrath: clause 2\'s hidden aura. Opens the window when it comes while '
          'Divine Illumination is up, closes it when it goes.',
)
scripted_by(prophet_of_wrath_window_226661, 'spell_custom_prophet_of_wrath_window_clause')

prophet_of_wrath_window_226662 = spell(
    id=P.SPELL_PROPHET_OF_WRATH_WINDOW, name='Prophet of Wrath', school=School.HOLY, attributes=ATTR0_NO_AURA_CANCEL,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=DIVINE_ILLUMINATION_MS,
    effects=[kit.self_aura(AuraType.MOD_CRIT_DAMAGE_BONUS, P.CRIT_DAMAGE_PCT, misc_value=P.SCHOOL_MASK_ARCANE_HOLY),
             kit.self_aura(AuraType.PERIODIC_DUMMY, 0, amplitude=WINDOW_TICK_MS)],
    spell_icon_id=P.ICON_WINDOW,
    notes='Classless enchants W2, Prophet of Wrath: the window, on the player only while their Divine Illumination is '
          'up and clause 2 is active (spell_custom_prophet_of_wrath_window). Aura 163 misc Arcane | Holy +30% crit '
          'damage; a 1 s periodic dummy that ends it once Illumination or the clause is gone. Class set 0, not '
          'cancelable, never saved, gone on death.',
    raw_overrides=kit_raw(WINDOW_BUFF_TEXT, WINDOW_BUFF_TEXT, instant=True, AttributesEx=kit.ATTR1_NO_THREAT,
                          AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS),
)
custom_attr(prophet_of_wrath_window_226662, kit.ATTR0_CU_AURA_CANNOT_BE_SAVED)
scripted_by(prophet_of_wrath_window_226662, 'spell_custom_prophet_of_wrath_window')

# The stock spells: Divine Illumination opens and closes the window; Arcane Blast, the Arcane Missile and the Shadow
# Missile (Disciple of Arugal) take the Holy school in it and lengthen Illumination.
scripted_by(P.DIVINE_ILLUMINATION, 'spell_custom_prophet_of_wrath_illumination')
for _spell in (*P.WINDOW_SPELLS, P.SHADOW_MISSILE):
    scripted_by(_spell, 'spell_custom_prophet_of_wrath_arcane')
