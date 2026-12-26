"""
Classless enchants W2, Verdant Convergence: the spells
(`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md` section 4, Verdant Convergence). Ids, numbers and
definitions: `lib/mystic_enchants_w2/verdant_convergence.py`. Shared pieces: `lib/mystic_enchants_kit.py`. Scripts:
`src/server/scripts/Custom/custom_enchant_verdant_convergence.cpp`.

- 226620: the hidden aura of the slotted enchant. Its removal takes Dawn away.
- 226621: clause 1's hidden aura. A family-0 proc row on direct spell damage; the script keeps Earth Shock and calls
  the shared Eclipse trigger for Solar (never a cast of 48517).
- 226622 Sunburst (taught, Druid Balance tab): 2 sec cast, 12 sec cooldown, a hit on the target, a splash on up to 4
  enemies within 8 yards of it, a DoT on the target. Family 14 with no class bits: no class modifier or row reaches it.
- 226623: clause 3's hidden aura, a 0.5 sec clock that grants Dawn every 4 sec of Lunar Eclipse.
- 226624 Dawn: up to 3 charges, 60 sec. Casting time and cooldown -100% on family 14 with no mask (Sunburst alone);
  each Sunburst cast takes one charge (Player::RemoveSpellMods; no spell_proc row on purpose). While it is up, a
  Sunburst cooldown that was running is set aside and comes back when the last Dawn goes.
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import RANGE_SELF, AuraType, DispelType, Effect, EffectType, School, SpellModOp
from lib.dsl.dungeon_kit import kit_raw
from lib.dsl.registry import custom_attr, pot_text, procs_on, scripted_by, spell
from lib.mystic_enchants_w2 import verdant_convergence as P

TARGET_UNIT_TARGET_ENEMY = 6
TARGET_UNIT_DEST_AREA_ENEMY = 16
TARGET_DEST_TARGET_ENEMY = 53

ATTR0_NOT_SHAPESHIFTED = 0x10000    # Wrath's: castable in Moonkin Form only (ShapeshiftMask below)
ATTR3_DOT_STACKING_RULE = 0x80      # one DoT per caster
SHAPESHIFT_MOONKIN = 0x40000000     # Wrath's ShapeshiftMask
DEFENSE_MAGIC = 1
FACING_FRONT = 1
INTERRUPT_CASTING = 15              # Wrath's
GCD_CATEGORY = 133
GCD_MS = 1500
SPEED_WRATH = 20.0
VISUAL_WRATH = 3860                 # Wrath 5176: the Nature bolt and its burst

PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG = 0x10000
PROC_SPELL_TYPE_DAMAGE = 1
PROC_SPELL_PHASE_HIT = 2

DOT_TICKS = P.SUNBURST_DOT_DURATION_S // P.SUNBURST_DOT_TICK_S

# A tick's potency is at its own 2 sec time basis and the hit's at the 2 sec cast, so the seven ticks together are
# SUNBURST_DOT_POTENCY / SUNBURST_POTENCY of the hit (W1's Arctis and Fuego).
sunburst_226622 = spell(
    id=P.SPELL_SUNBURST, name='Sunburst', school=School.NATURE, dispel=DispelType.MAGIC,
    attributes=ATTR0_NOT_SHAPESHIFTED, cast_time_ms=P.SUNBURST_CAST_MS, cooldown_ms=P.SUNBURST_COOLDOWN_MS,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=P.SUNBURST_MANA_PCT, range_yards=P.SUNBURST_RANGE_YARDS,
    duration_ms=P.SUNBURST_DOT_DURATION_S * 1000,
    effects=[
        Effect(type=EffectType.SCHOOL_DAMAGE, sp_potency=P.SUNBURST_POTENCY, potency_kind='direct',
               implicit_target_a=TARGET_UNIT_TARGET_ENEMY),
        Effect(type=EffectType.SCHOOL_DAMAGE, sp_potency=P.SUNBURST_POTENCY, potency_kind='direct',
               implicit_target_a=TARGET_DEST_TARGET_ENEMY, implicit_target_b=TARGET_UNIT_DEST_AREA_ENEMY,
               radius_yards=P.SUNBURST_SPLASH_RADIUS),
        Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DAMAGE,
               sp_potency=P.SUNBURST_DOT_POTENCY * P.SUNBURST_CAST_MS / (DOT_TICKS * P.SUNBURST_DOT_TICK_S * 1000),
               potency_kind='periodic', amplitude=P.SUNBURST_DOT_TICK_S * 1000,
               implicit_target_a=TARGET_UNIT_TARGET_ENEMY),
    ],
    spell_icon_id=P.ICON_SUNBURST,
    notes='Classless enchants W2, Verdant Convergence: taught while the enchant is on (Druid Balance tab). A new '
          'Nature spell that counts as no other: spell family 14 (no stock or live spell has it), no class bits, so '
          'no class modifier or proc row reaches it; school ones do (Solar Eclipse raises it). 2 sec cast, 12 sec '
          f'cooldown, {P.SUNBURST_POTENCY:g} potency to the target (EFFECT_0) and to up to '
          f'{P.SUNBURST_SPLASH_TARGETS} other enemies within {P.SUNBURST_SPLASH_RADIUS:g} yards of it (EFFECT_1; '
          f'spell_enchant_verdant_convergence_sunburst drops the target and keeps the nearest '
          f'{P.SUNBURST_SPLASH_TARGETS}), {P.SUNBURST_DOT_POTENCY:g} over {P.SUNBURST_DOT_DURATION_S} sec on the '
          'target (EFFECT_2) [start]. Dawn 226624 makes it instant with no cooldown. One DoT per caster. Cast flags, '
          'range, Moonkin Form, GCD and look as Wrath.',
    raw_overrides=kit_raw(
        'Calls a burst of sunlight on the enemy, dealing {pot1} Nature damage to it and to up to '
        f'{P.SUNBURST_SPLASH_TARGETS} other enemies within {P.SUNBURST_SPLASH_RADIUS:g} yards of it, and an '
        'additional {pot3.total} Nature damage to the target over $d.',
        '{pot3} Nature damage every $t3 sec.',
        AttributesEx3=ATTR3_DOT_STACKING_RULE, DefenseType=DEFENSE_MAGIC, FacingCasterFlags=FACING_FRONT,
        InterruptFlags=INTERRUPT_CASTING, PreventionType=1, ProcChance=101, ShapeshiftMask=SHAPESHIFT_MOONKIN,
        Speed=SPEED_WRATH, SpellClassSet=P.FAMILY_SUNBURST, SpellLevel=P.SPELL_LEVEL, SpellVisualID_1=VISUAL_WRATH,
        StartRecoveryCategory=GCD_CATEGORY, StartRecoveryTime=GCD_MS),
)
scripted_by(sunburst_226622, 'spell_enchant_verdant_convergence_sunburst')

for _added in P.ADDED_SPELLS:
    if _added.taught:
        kit.taught_spell_rows(_added, kit.LINE_DRUID_BALANCE)

dawn_226624 = spell(
    id=P.SPELL_DAWN, name='Dawn', school=School.NATURE, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=P.DAWN_DURATION_S * 1000,
    effects=[
        kit.self_aura(AuraType.ADD_PCT_MODIFIER, -100, misc_value=int(SpellModOp.CASTING_TIME)),
        kit.self_aura(AuraType.ADD_PCT_MODIFIER, -100, misc_value=int(SpellModOp.COOLDOWN)),
    ],
    spell_icon_id=P.ICON_DAWN,
    notes=f'Classless enchants W2, Verdant Convergence: Dawn, up to {P.DAWN_MAX} charges, '
          f'{P.DAWN_DURATION_S} sec (a default), refreshed by each gain. Granted only by '
          'spell_enchant_verdant_convergence_dawn_clock, which sets the charges (ProcCharges is the cap). Casting '
          'time and cooldown -100% on family 14 with no class mask: they reach Sunburst alone (no other spell has '
          'family 14) and send no stock modifier packet. Each Sunburst cast takes one charge in '
          'Player::RemoveSpellMods, so Dawn has no spell_proc row and no proc flags on purpose. Its apply sets a '
          'running Sunburst cooldown aside, its removal puts it back (spell_enchant_verdant_convergence_dawn). '
          'Never saved; gone on death, with the enchant and at logout.',
    raw_overrides=kit_raw(
        'Your next Sunburst is instant and has no cooldown.',
        'Each charge makes one Sunburst instant with no cooldown.', instant=True,
        AttributesEx=kit.ATTR1_NO_THREAT, AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS, ProcCharges=P.DAWN_MAX,
        ProcTypeMask=0, SpellClassSet=P.FAMILY_SUNBURST),
)
custom_attr(dawn_226624, kit.ATTR0_CU_AURA_CANNOT_BE_SAVED)
scripted_by(dawn_226624, 'spell_enchant_verdant_convergence_dawn')

verdant_convergence_solar_226621 = kit.enchant_aura(
    P.SPELL_VERDANT_CONVERGENCE_SOLAR, 'Verdant Convergence', P.SOLAR_TEXT, icon=P.ICON_SUNBURST,
    school=School.NATURE,
    notes='Classless enchants W2, Verdant Convergence: clause 1\'s hidden aura. A family-0 row (Earth Shock is a '
          'shaman spell, cast by anyone here) on direct spell damage, HIT phase; '
          'spell_enchant_verdant_convergence_solar keeps Earth Shock (first rank, OriginalOf) and calls '
          'MysticEnchants::Eclipse::TryTrigger for Solar, which keeps the talent, the one side and the 30 sec.',
    ProcTypeMask=PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG, ProcChance=100,
)
procs_on(verdant_convergence_solar_226621, PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG,
         spell_type_mask=PROC_SPELL_TYPE_DAMAGE, spell_phase_mask=PROC_SPELL_PHASE_HIT, chance=100)
scripted_by(verdant_convergence_solar_226621, 'spell_enchant_verdant_convergence_solar')

verdant_convergence_dawn_226623 = kit.enchant_aura(
    P.SPELL_VERDANT_CONVERGENCE_DAWN, 'Verdant Convergence', P.DAWN_TEXT,
    effects=[kit.self_aura(AuraType.PERIODIC_DUMMY, 0, amplitude=P.DAWN_TICK_MS)], icon=P.ICON_DAWN,
    school=School.NATURE,
    notes=f'Classless enchants W2, Verdant Convergence: clause 3\'s hidden aura, a {P.DAWN_TICK_MS} ms clock. '
          'spell_enchant_verdant_convergence_dawn_clock reads how long Lunar Eclipse 48518 has been up and grants '
          f'one Dawn per {P.DAWN_INTERVAL_S} sec of it, up to {P.DAWN_MAX} held. While the clause is not usable it '
          'takes Dawn away.',
)
scripted_by(verdant_convergence_dawn_226623, 'spell_enchant_verdant_convergence_dawn_clock')

_HIT_AVG = pot_text(sunburst_226622, variant='avg')
_DOT_TOTAL = pot_text(sunburst_226622, 3, variant='total')

verdant_convergence_226620 = kit.enchant_aura(
    P.SPELL_VERDANT_CONVERGENCE_AURA, 'Verdant Convergence', ' '.join((
        'Your Earth Shock hits trigger Solar Eclipse, as Starfire does.',
        f'Teaches you Sunburst: {_HIT_AVG} Nature damage to the target and up to {P.SUNBURST_SPLASH_TARGETS} '
        f'enemies within {P.SUNBURST_SPLASH_RADIUS:g} yards of it, and {_DOT_TOTAL} more to the target over '
        f'{P.SUNBURST_DOT_DURATION_S} sec.',
        f'During Lunar Eclipse you gain a Dawn every {P.DAWN_INTERVAL_S} sec, up to {P.DAWN_MAX}; each makes one '
        'Sunburst instant with no cooldown, and it stays for your next Solar Eclipse.')),
    icon=P.ICON_SUNBURST, school=School.NATURE,
    notes='Classless enchants W2, Verdant Convergence: the slotted enchant aura (hidden, never saved). Its removal '
          'takes Dawn away (spell_enchant_verdant_convergence_enchant), which puts a set-aside Sunburst cooldown '
          'back.',
)
scripted_by(verdant_convergence_226620, 'spell_enchant_verdant_convergence_enchant')
