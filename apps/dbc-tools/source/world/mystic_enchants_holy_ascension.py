"""
Classless enchants W3, Holy Ascension: the spells (`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md`
section 4, Holy Ascension). Ids, numbers and definitions: `lib/mystic_enchants_w3/holy_ascension.py`. Shared pieces:
`lib/mystic_enchants_kit.py`. Scripts: `src/server/scripts/Custom/custom_enchant_holy_ascension.cpp`.

- 226820: the hidden aura of the slotted enchant. Its `spell_proc` row is every finished Holy spell cast (family 0,
  phase CAST); the script keeps Holy Fire (`MysticEnchants::OriginalOf`) and puts up a fresh 226821. Triggered casts
  never proc. Its removal takes 226821 and 226823 away.
- 226821 Holy Ascension: the visible buff, 15 sec. EFFECT_0 is the Exorcism part (its percent, 0 once spent or when
  clause 1 is not active), EFFECT_1 the Holy Shock part (100, likewise for clause 2). The server reads the two amounts;
  the buff goes when both are 0. Second bindings on Exorcism 879 (BeforeHit +30%, then the wave) and on Holy Shock's
  damage 25912 (spends; its sure crit is a hook in Unit::SpellDoneCritChance, only inside a real Holy Shock's cast, so
  never on Divine Toll's Shocks) spend their part.
- 226822 Ascended Wave: the Exorcism part's Holy wave, at up to 5 other enemies within 8 yd of the Exorcism's target.
  Its damage is 50% of that Exorcism's hit (passed in effect 2's value and set by its script); its own potency, half of
  Exorcism's, is only the fallback and the tooltip number. Family 0 and category 0, so it never inherits Exorcism's sure
  crit on Demons and Undead; suppresses the caster's procs.
- 226823 Light of the Ascended: clause 3, 15 sec; a second binding on Smite 585 adds 40% to its hit and spends it.
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import kit_raw
from lib.dsl.registry import custom_attr, procs_on, scripted_by, spell
from lib.mystic_enchants_w3 import holy_ascension as P

PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG = 0x10000
PROC_SPELL_PHASE_CAST = 0x1
PROC_HIT_NORMAL = 0x1
PROC_HIT_CRITICAL = 0x2
SCHOOL_MASK_HOLY = 0x2
TARGET_UNIT_TARGET_ENEMY = 6
RANGE_ANY = 50000.0             # script-cast on a unit up to 8 yd past the target: a spell without a range gets none
ATTR2_IGNORE_LINE_OF_SIGHT = 0x4    # the script already checked line of sight from the Exorcism's target

VISUAL_EXORCISM = 324           # Exorcism 879's: the holy strike on the target

ascended_wave_226822 = spell(
    id=P.SPELL_ASCENDED_WAVE, name='Ascended Wave', school=School.HOLY, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_ANY,
    effects=[
        Effect(type=EffectType.SCHOOL_DAMAGE, sp_potency=P.EXORCISM_SP_POTENCY * P.WAVE_PCT / 100,
               ap_potency=P.EXORCISM_AP_POTENCY * P.WAVE_PCT / 100, potency_kind='direct',
               implicit_target_a=TARGET_UNIT_TARGET_ENEMY),
        # The Exorcism's share: EnchantHolyAscension.cpp passes it as this effect's value (DieSides 0, so the value
        # arrives as passed), and spell_custom_holy_ascension_wave sets the hit to it.
        Effect(type=EffectType.DUMMY, base_points=0, die_sides=0, implicit_target_a=TARGET_UNIT_TARGET_ENEMY),
    ],
    spell_icon_id=P.ICON_EXORCISM,
    notes='Classless enchants W3, Holy Ascension: the Holy wave an Exorcism sends when it spends Holy Ascension, at '
          'up to 5 other enemies within 8 yd of its target. Its script sets the hit to 50% of the Exorcism\'s hit '
          '(with the 30%, before its crit, without its target\'s taken modifiers), passed in effect 2\'s value; the '
          'potency, half of Exorcism\'s spell and attack power split, is the fallback and the tooltip number. Family '
          '0 and category 0; suppresses the caster\'s procs.',
    raw_overrides=kit_raw(
        'Deals Holy damage equal to half of the Exorcism that sent it.', instant=True,
        AttributesEx=kit.ATTR1_NO_THREAT, AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT,
        AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS, DefenseType=1, ProcChance=101,
        SpellLevel=P.SPELL_LEVEL_EXORCISM, SpellVisualID_1=VISUAL_EXORCISM),
)
scripted_by(ascended_wave_226822, 'spell_custom_holy_ascension_wave')

holy_ascension_226821 = spell(
    id=P.SPELL_HOLY_ASCENSION_BUFF, name='Holy Ascension', school=School.HOLY, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=P.DURATION_S * 1000,
    effects=[kit.self_aura(AuraType.DUMMY, P.EXORCISM_BONUS_PCT), kit.self_aura(AuraType.DUMMY, P.HOLY_SHOCK_CRIT_PCT)],
    spell_icon_id=P.ICON,
    notes='Classless enchants W3, Holy Ascension: the buff each Holy Fire cast puts up fresh. EFFECT_0 is the Exorcism '
          'part\'s percent, EFFECT_1 the Holy Shock part\'s (the scripts set a part to 0 when it is spent, or at the '
          'grant when its clause is not active); the buff goes when both are 0. Not saved, and removed with the '
          'enchant aura.',
    raw_overrides=kit_raw(
        'Your next Exorcism deals more damage and sends a Holy wave, and your next Holy Shock is a critical strike.',
        f'Your next Exorcism deals $s1% more damage and sends a Holy wave for {P.WAVE_PCT}% of its damage to up to '
        f'{P.WAVE_TARGETS} other enemies within {P.WAVE_RADIUS} yards of its target. Your next Holy Shock on an enemy '
        'is a critical strike.', instant=True, AttributesEx=kit.ATTR1_NO_THREAT,
        AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS),
)
custom_attr(holy_ascension_226821, kit.ATTR0_CU_AURA_CANNOT_BE_SAVED)

light_of_the_ascended_226823 = spell(
    id=P.SPELL_LIGHT_OF_THE_ASCENDED, name='Light of the Ascended', school=School.HOLY, cast_time_ms=0,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=P.LIGHT_DURATION_S * 1000, effects=[kit.self_aura(AuraType.DUMMY, P.LIGHT_BONUS_PCT)],
    spell_icon_id=P.ICON_LIGHT,
    notes='Classless enchants W3, Holy Ascension: a spend of either part of Holy Ascension grants it (fresh); the next '
          'Smite hit takes it (spell_custom_holy_ascension_smite). EFFECT_0 is the percent, for the tooltip; the '
          'server reads EnchantHolyAscension.h. Not saved, and removed with the enchant aura.',
    raw_overrides=kit_raw(
        'Your next Smite deals more damage.', 'Your next Smite deals $s1% more damage.', instant=True,
        AttributesEx=kit.ATTR1_NO_THREAT, AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS),
)
custom_attr(light_of_the_ascended_226823, kit.ATTR0_CU_AURA_CANNOT_BE_SAVED)

holy_ascension_226820 = kit.enchant_aura(
    P.SPELL_HOLY_ASCENSION_AURA, 'Holy Ascension',
    ' '.join((
        P.EXORCISM_TEXT.replace(f'{P.EXORCISM_BONUS_PCT}%', f'${P.SPELL_HOLY_ASCENSION_BUFF}s1%'),
        P.HOLY_SHOCK_TEXT,
        P.LIGHT_TEXT.replace(f'{P.LIGHT_BONUS_PCT}%', f'${P.SPELL_LIGHT_OF_THE_ASCENDED}s1%'),
    )),
    icon=P.ICON, school=School.HOLY,
    notes='Classless enchants W3, Holy Ascension: the slotted enchant aura (hidden, never saved). Procs on every '
          'finished Holy spell cast; the script keeps Holy Fire (OriginalOf 14914). Its removal takes Holy Ascension '
          'and Light of the Ascended away.',
    ProcTypeMask=PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG, ProcChance=100,
)
# Family 0: a spell that counts as Holy Fire may be of any family; the script checks OriginalOf. Phase CAST (a missed
# Holy Fire still grants it; Kindled Faith's instant one counts). Triggered casts never proc (AttributesMask 0).
procs_on(holy_ascension_226820, PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG, school_mask=SCHOOL_MASK_HOLY,
         spell_phase_mask=PROC_SPELL_PHASE_CAST, hit_mask=PROC_HIT_NORMAL | PROC_HIT_CRITICAL, chance=100)
scripted_by(holy_ascension_226820, 'spell_custom_holy_ascension_enchant')

# Second bindings beside the stock scripts (spell_pal_exorcism_radiant, spell_pal_seal_builder,
# spell_pal_holy_shock_hit, spell_pri_holy_word_engine, spell_pri_surge_of_light_consume stay).
scripted_by(P.EXORCISM, 'spell_custom_holy_ascension_exorcism')
scripted_by(P.HOLY_SHOCK_DAMAGE, 'spell_custom_holy_ascension_holy_shock')
scripted_by(P.SMITE, 'spell_custom_holy_ascension_smite')
