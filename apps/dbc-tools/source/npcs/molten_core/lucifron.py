"""
Molten Core build D1: Lucifron's data (docs/dungeons/molten-core-lucifron-rework.md; HANDOFF s3.2, s3.7). Spells
224900-224925 of the slice 224900-224999, creatures 302265-302268 of 302265-302274 (`._common` SPELL_SLICES). The C++
twin is modules/mod-dungeon-bosses src/MoltenCore/LucifronLogic.h (the ids and the numbers) and
boss_lucifron_rework.cpp; lib/test_mcore_lucifron.py pins both sides. His texts, his patrol and the two Protectors'
removal are the hand rev data/sql/updates/pending_db_world/rev_lucifron_molten_core.sql.

Bound here: Lucifron 12118 (boss_lucifron_rework). The Protectors 12119 leave the map: only their SmartAI flag is
cleared. Health is the script's. The raid heroic templates, spawn bits and immunity rows are WP H's.

Creatures (his summons; health and kneeling by script; no loot, no XP):
- 302265 the warrior, 302266 the mage, 302267 the priest, 302268 the rogue (heroic).

  224900  Curse of Doom           the 10 s fuse; a Curse (the script's clock owns the hit)
  224901  Curse of Doom           80% when it ends (Shadow)
  224902  Curse of Elements       every hit taken adds a Weakness stack; a Curse
  224903  Curse of Elements       the same on a tank: its own id for the bots' urgent dispel and taunt swap
  224904  Weakness                +15% damage taken a stack, 5 at most; leaves with the curse, no dispel
  224905  Curse of Exhaustion     60% slower; a Curse
  224906  Curse of Recklessness   heroic: +25% damage dealt and taken; a Curse
  224907  Lucifron's Curse        look: the curse round
  224908  Shadow Shock            8% to the whole raid (Shadow)
  224909  Bound                   a captive kneels; the bots read it as "leave it"
  224910  Bound Anew              still standing at the next wave: +25% damage done
  224911  Under His Will          look: a captive is sent, the rogue appears
  224912  Heroic Leap             look: the warrior's leap
  224913  Heroic Leap             60% within 8 yd, by the registry
  224914  Knocked Down            a 2 s stun
  224915  Thunder Clap            look: the clap
  224916  Thunder Clap            15% within 8 yd and 20% slower attacks for 8 s
  224917  Flamestrike             the mage's 3 s bar; not interruptible
  224918  Flamestrike             50% within 8 yd (Fire), by the registry
  224919  Flamestrike             look: the ground burns for 8 s, on the shared stalker
  224920  Flamestrike             20% every 2 s on it (Fire), by the registry
  224921  Heal                    the priest's 2.5 s cast: the fight's one interrupt
  224922  Heal                    what it heals, by the script
  224923  Renew                   2% of the warrior's health every 3 s for 15 s; Magic (a purge takes it)
  224924  Hunted                  heroic: the ring under the player the rogue hunts (yellow)
  224925  Ambush                  heroic: the rogue's opener, 60%
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import ATTR2_IGNORE_LINE_OF_SIGHT
from lib.dsl.registry import creature_model, creature_template, creature_template_columns, spell

from ._common import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR0_NO_IMMUNITIES,
    ATTR1_NO_REDIRECTION,
    ATTR1_NO_REFLECTION,
    ATTR1_NO_THREAT,
    ATTR2_CANT_CRIT,
    ATTR3_ALWAYS_HIT,
    ATTR3_IGNORE_CASTER_MODIFIERS,
    ATTR4_NO_CAST_LOG,
    KIT_CREATURE,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    TYPE_HUMANOID,
    aura_text,
    boss_binding,
    cast_bar,
    kit_raw,
    resolve_copy,
    self_visual,
)
from ._visuals import (
    BRAND_SV_MARKER_YELLOW,
    LUC_SV_AMBUSH,
    LUC_SV_CHARGE,
    LUC_SV_CURSE,
    LUC_SV_DOOM,
    LUC_SV_ENRAGE,
    LUC_SV_FLAMESTRIKE,
    LUC_SV_HEAL,
    LUC_SV_KNEEL,
    LUC_SV_LEAP,
    LUC_SV_RENEW,
    LUC_SV_SHADOW_SHOCK,
    LUC_SV_THUNDER_CLAP,
)

_D1 = 'Molten Core WP D1'

LUCIFRON = 12118
PROTECTOR = 12119

# --- ids (LucifronLogic.h: the same names; the test pins them) --------------------------------------------------------

SPELL_CURSE_OF_DOOM = 224900
SPELL_DOOM_HIT = 224901
SPELL_CURSE_OF_ELEMENTS = 224902
SPELL_CURSE_OF_ELEMENTS_TANK = 224903
SPELL_WEAKNESS = 224904
SPELL_CURSE_OF_EXHAUSTION = 224905
SPELL_CURSE_OF_RECKLESSNESS = 224906
SPELL_CURSE_ROUND = 224907
SPELL_SHADOW_SHOCK = 224908
SPELL_BOUND = 224909
SPELL_EMPOWERED = 224910
SPELL_SENT = 224911
SPELL_LEAP = 224912
SPELL_LEAP_HIT = 224913
SPELL_KNOCKDOWN = 224914
SPELL_THUNDER_CLAP = 224915
SPELL_THUNDER_CLAP_HIT = 224916
SPELL_FLAMESTRIKE = 224917
SPELL_FLAMESTRIKE_HIT = 224918
SPELL_FLAMESTRIKE_GROUND = 224919
SPELL_FLAMESTRIKE_BURN = 224920
SPELL_HEAL = 224921
SPELL_HEAL_AMOUNT = 224922
SPELL_RENEW = 224923
SPELL_HUNTED = 224924
SPELL_AMBUSH = 224925

NPC_CAPTIVE_WARRIOR = 302265
NPC_CAPTIVE_MAGE = 302266
NPC_CAPTIVE_PRIEST = 302267
NPC_CAPTIVE_ROGUE = 302268

SCRIPT_CAPTIVE = 'npc_mcore_lucifron_captive'

# --- numbers (LucifronLogic.h Tune: the test pins each pair) ----------------------------------------------------------

DOOM_MS = 11000                     # the 10 s fuse and the script's 1 s of slack
CURSE_MS = 30000
WEAKNESS_PCT = 15                   # a stack
WEAKNESS_MAX = 5
WEAKNESS_MS = 60000                 # a safety net: the script takes it off with the curse
EXHAUSTION_PCT = 60
RECKLESS_PCT = 25
EMPOWERED_PCT = 25
KNOCKDOWN_MS = 2000
CLAP_SLOW_PCT = 20
CLAP_SLOW_MS = 8000
FLAMESTRIKE_CAST_MS = 3000
HEAL_CAST_MS = 2500
RENEW_MS = 15000
RENEW_TICK_MS = 3000

# --- engine values (SharedDefines.h, SpellAuraDefines.h) --------------------------------------------------------------

_DISPEL_MAGIC = 1
_DISPEL_CURSE = 2
_MECHANIC_SNARE = 11
_MECHANIC_STUN = 12
_SCHOOL_MASK_ALL = 127
_DEFENSE_MAGIC = 1
_PREVENTION_SILENCE = 1
_INTERRUPT_KICK = 15                # movement, pushback, the interrupt, the auto attack
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000
_FLAGS_EXTRA_NO_XP = 0x40
_FLAGS_EXTRA_NO_ASSIST = 0x02000000 | 0x04000000    # neither calls for help nor answers a call
_IMMUNITY_STUN_SILENCE_OPEN = -225  # a stock set: charm, fear, root, snare and the like; stun and silence land

# Stock icons (client Spell.dbc).
_ICON_CURSE = 9                     # Lucifron's Curse 19703
_ICON_DOOM = 91
_ICON_ELEMENTS = 55
_ICON_WEAKNESS = 543
_ICON_EXHAUSTION = 228
_ICON_RECKLESSNESS = 93
_ICON_SHADOW_SHOCK = 213
_ICON_BOUND = 1
_ICON_ENRAGE = 957
_ICON_LEAP = 3149
_ICON_KNOCKDOWN = 148
_ICON_THUNDER_CLAP = 199
_ICON_FLAMESTRIKE = 37
_ICON_HEAL = 104
_ICON_RENEW = 321
_ICON_AMBUSH = 856

_FIXED_PCT = f'{_D1}: a flat percent the design fixes, not a damage or healing value'
_SCRIPT_AMOUNT = f'{_D1}: boss_lucifron_rework.cpp sets the amount per target at the cast'

# A script-amount hit: exactly the script's number (no crit, no miss, no threat, nothing of the caster's).
_RAW_HIT = dict(
    AttributesEx=ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION | ATTR1_NO_THREAT,
    AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT | ATTR2_CANT_CRIT,
    AttributesEx3=ATTR3_ALWAYS_HIT | ATTR3_IGNORE_CASTER_MODIFIERS,
    AttributesEx4=ATTR4_NO_CAST_LOG,
    DefenseType=_DEFENSE_MAGIC,
)


# --- the creatures ----------------------------------------------------------------------------------------------------

lucifron_12118 = creature_template_columns(LUCIFRON, **boss_binding(LUCIFRON))
protector_12119 = creature_template_columns(PROTECTOR, AIName='')       # its spawns and SmartAI rows go in the rev


def _captive(entry: int, name: str, display: int, unit_class: int, damage: float) -> dict:
    """A mind controlled adventurer: attackable between a wave and its fall; the script flags the kneeling ones."""
    row = creature_template(
        entry, name,
        **{**KIT_CREATURE, 'type': TYPE_HUMANOID, 'unit_flags': 0, 'minlevel': 62, 'maxlevel': 62, 'rank': 1,
           'unit_class': unit_class, 'HealthModifier': 10.0, 'DamageModifier': damage, 'lootid': 0,
           'pickpocketloot': 0, 'skinloot': 0, 'mingold': 0, 'maxgold': 0, 'detection_range': 0.0, 'RegenHealth': 0,
           'CreatureImmunitiesId': _IMMUNITY_STUN_SILENCE_OPEN,
           'flags_extra': _FLAGS_EXTRA_NO_XP | _FLAGS_EXTRA_NO_ASSIST, 'ScriptName': SCRIPT_CAPTIVE},
    )
    creature_model(entry, display_id=display)
    return row


captive_warrior_302265 = _captive(NPC_CAPTIVE_WARRIOR, 'Mind Controlled Warrior', 1504, 1, 8.0)
captive_mage_302266 = _captive(NPC_CAPTIVE_MAGE, 'Mind Controlled Mage', 3292, 2, 0.0)
captive_priest_302267 = _captive(NPC_CAPTIVE_PRIEST, 'Mind Controlled Priest', 1495, 2, 0.0)
captive_rogue_302268 = _captive(NPC_CAPTIVE_ROGUE, 'Mind Controlled Rogue', 5907, 1, 3.0)


# --- builders ---------------------------------------------------------------------------------------------------------

def _pct(aura: AuraType, amount: int, *, misc: int = 0, mechanic: int = 0,
         target: int = TARGET_UNIT_TARGET_ANY) -> Effect:
    return Effect(type=EffectType.APPLY_AURA, apply_aura=aura, base_points=amount, die_sides=0, misc_value=misc,
                  mechanic=mechanic, implicit_target_a=target, potency_excluded=_FIXED_PCT)


_DUMMY = Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                implicit_target_a=TARGET_UNIT_TARGET_ANY)


def _debuff(spell_id: int, name: str, duration_ms: int, effects: list, text: str, notes: str, *, icon: int,
            visual: int = 0, dispel: int = _DISPEL_CURSE, school: School = School.SHADOW, mechanic: int = 0,
            attributes: int = ATTR0_AURA_IS_DEBUFF, **raw):
    """An aura of his on a player; a Curse unless `dispel` says otherwise. An immunity may take it."""
    columns = kit_raw(text, aura_text(text), instant=True,
                      AttributesEx=ATTR1_NO_THREAT | ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION,
                      AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT,
                      AttributesEx3=ATTR3_ALWAYS_HIT | ATTR3_IGNORE_CASTER_MODIFIERS,
                      AttributesEx4=ATTR4_NO_CAST_LOG, AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP, **raw)
    if visual:
        columns['SpellVisualID_1'] = visual
    return spell(
        id=spell_id, name=name, school=school, dispel=dispel, mechanic=mechanic, attributes=attributes,
        cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=150.0,
        duration_ms=duration_ms, effects=effects, spell_icon_id=icon, notes=notes, raw_overrides=columns,
    )


def _hit(spell_id: int, name: str, school: School, visual: int, notes: str, *, icon: int, text: str = '',
         duration_ms: int = 0, more_effects: tuple = ()):
    """One player, the script's amount (RefFlat, set at the cast)."""
    raw = kit_raw(text, aura_text(text) if more_effects else '', instant=True, SpellVisualID_1=visual,
                  InterruptFlags=0, PreventionType=0, **_RAW_HIT)
    return spell(
        id=spell_id, name=name, school=school, dispel=0, mechanic=0,
        attributes=ATTR0_AURA_IS_DEBUFF if more_effects else 0, cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=150.0, duration_ms=duration_ms,
        effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_points=0, die_sides=0,
                        implicit_target_a=TARGET_UNIT_TARGET_ANY, potency_excluded=_SCRIPT_AMOUNT), *more_effects],
        spell_icon_id=icon, notes=notes, raw_overrides=raw,
    )


def _worn(spell_id: int, name: str, duration_ms: int, visual: int, effects: list, text: str, notes: str, *,
          icon: int, school: School = School.SHADOW):
    """An aura a unit of his puts on itself; no dispel."""
    return spell(
        id=spell_id, name=name, school=school, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
        cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
        duration_ms=duration_ms, effects=effects, spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(text, aura_text(text), instant=True, AttributesEx=ATTR1_NO_THREAT,
                              AttributesEx4=ATTR4_NO_CAST_LOG, SpellVisualID_1=visual, InterruptFlags=0),
    )


_SELF_DUMMY = Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                     implicit_target_a=TARGET_UNIT_CASTER)

# --- N1, H1: the curses -----------------------------------------------------------------------------------------------

curse_of_doom_224900 = _debuff(
    SPELL_CURSE_OF_DOOM, 'Curse of Doom', DOOM_MS, [_DUMMY], 'Heavy Shadow damage when the curse ends.',
    f'{_D1}, N1: the 10 s fuse. The script\'s clock hits with 224901 and removes this; a curse removal before that '
    'takes the hit away. The aura outlasts the clock by 1 s, so a missing one was removed.',
    icon=_ICON_DOOM, visual=LUC_SV_DOOM,
)
doom_hit_224901 = _hit(
    SPELL_DOOM_HIT, 'Curse of Doom', School.SHADOW, LUC_SV_SHADOW_SHOCK,
    f'{_D1}, N1: 80% of the reference row when Doom ends.', icon=_ICON_DOOM,
)

_ELEMENTS_TEXT = 'Every hit taken adds Weakness.'
curse_of_elements_224902 = _debuff(
    SPELL_CURSE_OF_ELEMENTS, 'Curse of Elements', CURSE_MS, [_DUMMY], _ELEMENTS_TEXT,
    f'{_D1}, N1: a damage hook counts the bearer\'s hits, the script adds the stacks (224904).',
    icon=_ICON_ELEMENTS, visual=LUC_SV_CURSE,
)
curse_of_elements_tank_224903 = _debuff(
    SPELL_CURSE_OF_ELEMENTS_TANK, 'Curse of Elements', CURSE_MS, [_DUMMY], _ELEMENTS_TEXT,
    f'{_D1}, N4: 224902 on a tank, under its own id: the bots remove it at once and swap on it.',
    icon=_ICON_ELEMENTS, visual=LUC_SV_CURSE,
)
weakness_224904 = _debuff(
    SPELL_WEAKNESS, 'Weakness', WEAKNESS_MS,
    [_pct(AuraType.MOD_DAMAGE_PERCENT_TAKEN, WEAKNESS_PCT, misc=_SCHOOL_MASK_ALL)], 'Damage taken increased.',
    f'{_D1}, N1: +15% damage taken a stack, 5 at most. The script removes it with the curse; its own duration is a '
    'safety net.',
    icon=_ICON_WEAKNESS, dispel=0, CumulativeAura=WEAKNESS_MAX,
)
curse_of_exhaustion_224905 = _debuff(
    SPELL_CURSE_OF_EXHAUSTION, 'Curse of Exhaustion', CURSE_MS,
    [_pct(AuraType.MOD_DECREASE_SPEED, -EXHAUSTION_PCT, mechanic=_MECHANIC_SNARE)], 'Movement slowed.',
    f'{_D1}, N1: 60% slower; the bearer has to leave for the warrior\'s Leap early.',
    icon=_ICON_EXHAUSTION, visual=LUC_SV_CURSE, mechanic=_MECHANIC_SNARE,
)
curse_of_recklessness_224906 = _debuff(
    SPELL_CURSE_OF_RECKLESSNESS, 'Curse of Recklessness', CURSE_MS,
    [_pct(AuraType.MOD_DAMAGE_PERCENT_DONE, RECKLESS_PCT, misc=_SCHOOL_MASK_ALL),
     _pct(AuraType.MOD_DAMAGE_PERCENT_TAKEN, RECKLESS_PCT, misc=_SCHOOL_MASK_ALL)],
    'Damage dealt and damage taken increased.',
    f'{_D1}, H1 (heroic): +25% damage dealt and taken; the rogue hunts its bearer.',
    icon=_ICON_RECKLESSNESS, visual=LUC_SV_CURSE,
)
curse_round_224907 = self_visual(
    SPELL_CURSE_ROUND, "Lucifron's Curse", LUC_SV_CURSE, f'{_D1}, N1: his hands as a curse round goes out. Look only.',
    icon=_ICON_CURSE, school=School.SHADOW,
)

# --- N3 ---------------------------------------------------------------------------------------------------------------

shadow_shock_224908 = _hit(
    SPELL_SHADOW_SHOCK, 'Shadow Shock', School.SHADOW, LUC_SV_SHADOW_SHOCK,
    f'{_D1}, N3: 8% of the reference row to every player, every 5 s.', icon=_ICON_SHADOW_SHOCK,
)

# --- N2: the bound party ----------------------------------------------------------------------------------------------

bound_224909 = _worn(
    SPELL_BOUND, 'Bound', -1, LUC_SV_KNEEL, [_SELF_DUMMY], 'Kneels under his will.',
    f'{_D1}, N2: a captive kneels until the next wave (SV 14427, the kneel State). The script\'s flags make it '
    'untargetable; the bots\' lists read this aura.',
    icon=_ICON_BOUND,
)
empowered_224910 = _worn(
    SPELL_EMPOWERED, 'Bound Anew', -1, LUC_SV_ENRAGE,
    [_pct(AuraType.MOD_DAMAGE_PERCENT_DONE, EMPOWERED_PCT, misc=_SCHOOL_MASK_ALL, target=TARGET_UNIT_CASTER)],
    'Damage dealt increased.',
    f'{_D1}, N2: still standing when the next wave is sent. Its melee takes the aura; the abilities ignore caster '
    'modifiers, so the script raises their percent instead.',
    icon=_ICON_ENRAGE,
)
sent_224911 = self_visual(
    SPELL_SENT, 'Under His Will', LUC_SV_CHARGE, f'{_D1}, N2, H6: a captive is sent; the rogue appears. Look only.',
    icon=_ICON_CURSE, school=School.SHADOW,
)

leap_224912 = self_visual(
    SPELL_LEAP, 'Heroic Leap', LUC_SV_LEAP, f'{_D1}, N2a: the warrior readies his leap. Look only.', icon=_ICON_LEAP,
)
leap_hit_224913 = resolve_copy(
    SPELL_LEAP_HIT, 'Heroic Leap', School.NORMAL, 'The warrior lands.',
    f'{_D1}, N2a: 60% of the reference row within 8 yd. A copy of the resolve spell.', icon=_ICON_LEAP,
)
knockdown_224914 = _debuff(
    SPELL_KNOCKDOWN, 'Knocked Down', KNOCKDOWN_MS, [_pct(AuraType.MOD_STUN, 0, mechanic=_MECHANIC_STUN)], 'Stunned.',
    f'{_D1}, N2a: the Leap\'s rider, 2 s.', icon=_ICON_KNOCKDOWN, dispel=0, school=School.NORMAL,
    mechanic=_MECHANIC_STUN,
)

thunder_clap_224915 = self_visual(
    SPELL_THUNDER_CLAP, 'Thunder Clap', LUC_SV_THUNDER_CLAP, f'{_D1}, N2b: the clap. Look only.',
    icon=_ICON_THUNDER_CLAP,
)
thunder_clap_hit_224916 = _hit(
    SPELL_THUNDER_CLAP_HIT, 'Thunder Clap', School.NORMAL, 0,
    f'{_D1}, N2b: 15% of the reference row on every player within 8 yd of the warrior, and 20% slower attacks for 8 s '
    '(until his next clap).',
    icon=_ICON_THUNDER_CLAP, text='Attacks slowed.', duration_ms=CLAP_SLOW_MS,
    more_effects=(_pct(AuraType.MOD_MELEE_HASTE, -CLAP_SLOW_PCT),),
)

flamestrike_224917 = cast_bar(
    SPELL_FLAMESTRIKE, 'Flamestrike', FLAMESTRIKE_CAST_MS, 'Fire strikes the ground, which burns on.',
    f'{_D1}, N2c: the mage\'s 3 s bar beside the registry\'s circle. Not interruptible: the ground strike has to land.',
    icon=_ICON_FLAMESTRIKE, school=School.FIRE,
)
flamestrike_hit_224918 = resolve_copy(
    SPELL_FLAMESTRIKE_HIT, 'Flamestrike', School.FIRE, 'Fire strikes the ground.',
    f'{_D1}, N2c: 50% of the reference row within 8 yd. A copy of the resolve spell (Fire).', icon=_ICON_FLAMESTRIKE,
)
flamestrike_ground_224919 = _worn(
    SPELL_FLAMESTRIKE_GROUND, 'Flamestrike', -1, LUC_SV_FLAMESTRIKE, [_SELF_DUMMY], 'The ground burns.',
    f'{_D1}, N2c: the burning ground, worn by the shared stalker 302254 for its life. The shipped Flame Zone State, '
    '8 yd. Look only.',
    icon=_ICON_FLAMESTRIKE, school=School.FIRE,
)
flamestrike_burn_224920 = resolve_copy(
    SPELL_FLAMESTRIKE_BURN, 'Flamestrike', School.FIRE, 'The ground burns.',
    f'{_D1}, N2c: 20% of the reference row every 2 s on the burning ground, for 8 s. A copy of the resolve spell '
    '(Fire).',
    icon=_ICON_FLAMESTRIKE,
)

heal_224921 = spell(
    id=SPELL_HEAL, name='Heal', school=School.HOLY, cast_time_ms=HEAL_CAST_MS, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=150.0, duration_ms=0,
    effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_HEAL,
    notes=f'{_D1}, N2d: the priest\'s 2.5 s cast, the fight\'s one interrupt. It does nothing itself: the script '
          'heals with 224922 when it ends (heroic counts the Dooms then).',
    raw_overrides=kit_raw('Heals an ally.', SpellVisualID_1=LUC_SV_HEAL, InterruptFlags=_INTERRUPT_KICK,
                          PreventionType=_PREVENTION_SILENCE, DefenseType=_DEFENSE_MAGIC,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT),
)


def _heal_effect(effect_type: EffectType, **more) -> Effect:
    return Effect(type=effect_type, base_points=0, die_sides=0, implicit_target_a=TARGET_UNIT_TARGET_ANY,
                  potency_excluded=_SCRIPT_AMOUNT, **more)


heal_amount_224922 = spell(
    id=SPELL_HEAL_AMOUNT, name='Heal', school=School.HOLY, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=150.0, duration_ms=0, effects=[_heal_effect(EffectType.HEAL)],
    spell_icon_id=_ICON_HEAL,
    notes=f'{_D1}, N2d, H5: 5% of the target\'s health, heroic 5% more for every Doom ticking.',
    raw_overrides=kit_raw(instant=True, SpellVisualID_1=0, InterruptFlags=0, PreventionType=0, **_RAW_HIT),
)
renew_224923 = spell(
    id=SPELL_RENEW, name='Renew', school=School.HOLY, dispel=_DISPEL_MAGIC, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=150.0, duration_ms=RENEW_MS,
    effects=[_heal_effect(EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_HEAL, amplitude=RENEW_TICK_MS)],
    spell_icon_id=_ICON_RENEW,
    notes=f'{_D1}, N2d: on the warrior, 2% of his health every 3 s for 15 s (the script sets the amount); a purge '
          'takes it.',
    raw_overrides=kit_raw('Heals over time.', 'Healed over time.', instant=True, SpellVisualID_1=LUC_SV_RENEW,
                          InterruptFlags=0, PreventionType=0, **_RAW_HIT),
)

# --- H6: the rogue ----------------------------------------------------------------------------------------------------

hunted_224924 = _debuff(
    SPELL_HUNTED, 'Hunted', -1, [_DUMMY], 'A rogue is coming for you.',
    f'{_D1}, H6: on the player the rogue hunts, from his 3 s warning to the end of the hunt; the script takes it off. '
    'The yellow ring.',
    icon=_ICON_AMBUSH, visual=BRAND_SV_MARKER_YELLOW, dispel=0, school=School.NORMAL,
    attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES,
)
ambush_224925 = _hit(
    SPELL_AMBUSH, 'Ambush', School.NORMAL, LUC_SV_AMBUSH,
    f'{_D1}, H6: 60% of the reference row out of the shadows, behind his prey.', icon=_ICON_AMBUSH,
)
