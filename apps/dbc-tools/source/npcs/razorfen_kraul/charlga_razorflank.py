"""
Razorfen Kraul build D8, Charlga Razorflank (4421), the crone who drinks a god, normal and heroic
(.agents/plans/razorfen-kraul-build/razorfen-kraul-build.HANDOFF.md s3.5 D8 digest, s3.6, s3.8, s3.9 rows 9 and 10,
s7 #7, #8, #20; build spec docs/dungeons/razorfen-kraul-rework.md "Charlga Razorflank"). WP-D8 owns this file: its
spells sit in the kSpells slice 220730-220789 (modules/mod-dungeon-bosses src/RazorfenKraul/RazorfenKraulRework.h), its
creatures in 301891-301893; CharlgaLogic.h names the same ids at the same offsets (lib/test_razorfen_kraul_charlga.py
pins both sides). The hard mode's spells and units are D8H's (charlga_hard_mode.py).

- 4421 Charlga Razorflank: WP-S0's binding below (boss_binding: the boss script, SmartAI off (the S0 rev drops the
  stock rows), the s3.6 normal HealthModifier, immunity 1978 (slows work on her, s7 #8), INSTANCE_BIND with both assist
  flags, detection 12). One creature_template_columns call per entry (never declare it twice). Her spawn stays on the
  platform (s7 #20 A: she walks down at the pull). Her texts are the stock rows; the D8 rev
  rev_charlga_razorflank_razorfen_kraul.sql deletes one duplicate line (STOCK_TEXTS below).
- 301891 Blood of Agamaggan: the pool itself, the shipped blood quad (V DISPLAY_POOL) at pool_scale(3) (the script
  grows it from 0.3 of that over 3 s and scales it for another radius). The held Soak's anchor (KIT_HELPER, no heroic
  template).
- 301892 Bloodstain: the heroic stain's stalker, the same quad at the same scale. 301893 is spare.

Spells. Every number a hit carries is a percent of the reference row (the tank row on the tank): the registry's
resolve copies set it per target, the script hits by CastCustomSpell (base point 0, DungeonKit::RefFlatOn), Renew by
its base point (a share of her maximum health). Nothing here carries a damage number. The kick table (s3.5): Chain
Bolt is her one kickable cast (Nature, InterruptFlags 15, silence); Purity (Holy), the drink (Physical) and Stir the
Blood (Physical) are InterruptFlags 0 and PreventionType 0 and never share the kickable school (rule 26).

  220730  Chain Bolt          the 2.5 s bar at a player (a copy of 8292: SV 36), kickable
  220731  Chain Bolt          its landing on the target (script hit, Nature)
  220732  Chain Bolt          a jump within 8 yd of the target: resolve copy (Nature)
  220733  Purity              the 3 s bar (Holy, must land; the stock 8361's name and icon)
  220734  Purity              a drinker's 6 yd flare on another player: resolve copy (Holy, SV 11117)
  220735  Purity              the drinker's price and the stack extra (script hit, Holy, SV 11117)
  220736  Drink               her 2 s drink at a pool (Physical, must land, SV 147)
  220737  Swollen             her stacks: damage and size (Enlarge 8212's SV 860)
  220738  Renew               each drink: a heal over 10 s on her (a copy of 6077: Magic, SV 280)
  220739  Boar God's Blood    a player's stacks: damage and healing done (SV 15286)
  220740  Burning Blood       every 3 s per stack (script hit, Fire)
  220741  Thirst              on her while she walks to a pool (the bots' slow window)
  220742  Bloodstain          heroic: a stain's tick: resolve copy (Nature)
  220743  Stir the Blood      heroic: the 2 s bar (Physical, must land, SV 8508)
  220744  Stir the Blood      heroic: a stain's splash: resolve copy (Nature)
  220745  Blood Splash        heroic: the splash on a stain's stalker (SV 15253)
  220746-220789 spare.

Visual ids are WP-V's (._visuals; every look is unconfirmed until seen in game).
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import (
    ATTR1_NO_REDIRECTION,
    ATTR1_NO_REFLECTION,
    ATTR1_NO_THREAT,
    ATTR2_IGNORE_LINE_OF_SIGHT,
    RESOLVE_RAW,
    TARGET_UNIT_TARGET_ENEMY,
)
from lib.dsl.registry import creature_model, creature_template, creature_template_columns, spell

from ._common import (
    ATTR0_NO_IMMUNITIES,
    ATTR3_IGNORE_CASTER_MODIFIERS,
    ATTR4_NO_CAST_LOG,
    KIT_HELPER,
    TARGET_UNIT_CASTER,
    TYPE_NOT_SPECIFIED,
    aura_text,
    boss_binding,
    kit_raw,
    resolve_copy,
    self_visual,
)
from ._visuals import (
    CH_BOLT,
    CH_DRINK,
    CH_DRUNK,
    CH_PURITY_CAST,
    CH_PURITY_IMPACT,
    CH_RENEW,
    CH_SPLASH,
    CH_SWOLLEN,
    DISPLAY_POOL,
    pool_scale,
)

CHARLGA_RAZORFLANK = 4421

charlga_razorflank_4421 = creature_template_columns(CHARLGA_RAZORFLANK, **boss_binding(CHARLGA_RAZORFLANK))

_D8 = 'Razorfen Kraul build WP-D8 (Charlga Razorflank)'

# --- ids (CharlgaLogic.h CharlgaSpells: kSpellSlice.first + n) --------------------------------------------------------

SPELL_CHAIN_BOLT = 220730
SPELL_CHAIN_BOLT_HIT = 220731
SPELL_CHAIN_BOLT_JUMP = 220732
SPELL_PURITY = 220733
SPELL_PURITY_HIT = 220734
SPELL_PURITY_BURN = 220735
SPELL_DRINK = 220736
SPELL_SWOLLEN = 220737
SPELL_RENEW = 220738
SPELL_BOAR_GODS_BLOOD = 220739
SPELL_BLOOD_BURN = 220740
SPELL_THIRST = 220741
SPELL_STAIN_HIT = 220742
SPELL_STIR = 220743
SPELL_STIR_HIT = 220744
SPELL_SPLASH_LOOK = 220745
SPELLS_USED = 16

NPC_POOL = 301891
NPC_STAIN = 301892
HELPER_LEVEL = 27
POOL_RADIUS = 3.0

# --- numbers (CharlgaLogic.h Tune; the DT test pins them) -------------------------------------------------------------

BOLT_CAST_MS = 2500
PURITY_CAST_MS = 3000
DRINK_CAST_MS = 2000
STIR_CAST_MS = 2000
RENEW_MS = 10000
RENEW_TICK_MS = 2000
STACK_DAMAGE_PCT = 10               # Swollen and Boar God's Blood: +10% a stack
STACK_SCALE_PCT = 10                # Swollen: +10% size a stack
STACK_LIMIT = 255                   # the aura counter's limit; the script caps Swollen (normal 5) itself

# --- engine values (SharedDefines.h) ----------------------------------------------------------------------------------

_ATTR0_CANT_CANCEL = 0x80000000                     # Boar God's Blood: the player cannot right-click it off
_ATTR2_DO_NOT_RESET_COMBAT_TIMERS = 0x00020000      # a finished cast leaves her swing timer alone
_INTERRUPT_FLAGS_ALL = 15                           # movement, pushback, interrupt, abort on damage: kickable
_PREVENTION_SILENCE = 1
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000
_DISPEL_MAGIC = 1
_SCHOOL_MASK_ALL = 127

_SCRIPT_EXACT = f'{_D8}: an exact amount from the script (CastCustomSpell base point 0, RefFlatOn)'
_RENEW_EXCLUDED = f'{_D8}: the tick is set by the script (CastCustomSpell base point 0: her maximum health share)'
_STACK_EXCLUDED = f'{_D8}: a flat percent a stack (the stack meter), not a scaled amount'

# Icons of the stock spells each one stands in for (stock Spell.dbc SpellIconID, read 2026-12-10).
_ICON_CHAIN_BOLT = 165              # Chain Bolt 8292
_ICON_PURITY = 70                   # Purity 8361
_ICON_RENEW = 321                   # Renew 6077
_ICON_SWOLLEN = 63                  # Enlarge 8212
_ICON_BLOOD = 2725                  # Blood Boil 48721 (the blood, the burn, the stains, Stir the Blood)
_ICON_DRINK = 104                   # Drink Potion 3359 (her drink and her walk)

# Stir the Blood's cast look (INT queue, F-1e): the stock Blood Heal 36476's SpellVisualID 8508 (stock Spell.dbc, read
# 2026-12-10; precast kit 7191 BloodLust_Cast_Hand, cast kit 7278 beastwithin_state_base, impact kit 220
# BloodyExplosion). Kept here until _visuals.py takes it as CH_STIR_CAST (STAGE-F-1e shared-file request).
STIR_CAST_VISUAL = 8508

_RAW_BAR = dict(
    AttributesEx=ATTR1_NO_THREAT | ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION,
    AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT | _ATTR2_DO_NOT_RESET_COMBAT_TIMERS,
    AttributesEx4=ATTR4_NO_CAST_LOG,
)

# --- texts (rule 99): the stock creature_text 4421 rows, kept as they are (live SELECT 2026-12-10, all type 14 with
# their sounds and broadcast texts). The D8 rev deletes only (2, 1), a copy of group 3's line, so Talk(2) is always the
# Purity yell. CharlgaLogic.h CharlgaTexts names the groups. -----------------------------------------------------------

TEXT_COMMENT = 'Charlga Razorflank (Razorfen Kraul build D8)'
STOCK_TEXTS = [
    (0, 0, "Troublesome whelps. I'll teach you to interfere!"),         # aggro
    (1, 0, "Who's next?"),                                              # a kill
    (2, 0, 'You outsiders will pay for encroaching on our land!'),     # Purity
    (3, 0, 'Bah! My power rules here!'),                                # every drink and her death
    (4, 0, 'Our new allies will avenge us!'),                           # D8H's hard mode opener
]
DELETED_TEXTS = [(2, 1)]                                                # 'Bah! My power rules here!' (a copy of 3, 0)


# --- helpers ----------------------------------------------------------------------------------------------------------

def _bar(spell_id: int, name: str, school: School, cast_ms: int, desc: str, notes: str, *, icon: int, visual: int = 0,
         target: int, range_yd: float, kickable: bool = False):
    """A named cast bar with no effect of its own (the script lands the mechanic at its end, DungeonKit::BarLatch).
    Must-land bars: InterruptFlags 0 and PreventionType 0 (neither a kick nor a silence stops them). The kickable one
    (Chain Bolt): InterruptFlags 15 and the silence prevention. DefenseType 0: no melee haste shortens it."""
    raw = kit_raw(desc, InterruptFlags=_INTERRUPT_FLAGS_ALL if kickable else 0,
                  PreventionType=_PREVENTION_SILENCE if kickable else 0, DefenseType=0, **_RAW_BAR)
    if visual:
        raw['SpellVisualID_1'] = visual
    return spell(
        id=spell_id, name=name, school=school, dispel=0, mechanic=0, cast_time_ms=cast_ms, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=range_yd, duration_ms=0,
        effects=[Effect(type=EffectType.DUMMY, implicit_target_a=target)],
        spell_icon_id=icon, notes=notes, raw_overrides=raw,
    )


def _script_hit(spell_id: int, name: str, school: School, desc: str, notes: str, *, icon: int, visual: int = 0):
    """A hit whose amount the script sets (CastCustomSpell base point 0, DieSides 0: exact; RefFlatOn of the reference
    row, the tank row on the tank) with the resolve attribute set: no active defense, no redirection or reflection,
    no threat, cannot crit, always hits, ignores line of sight and caster modifiers (Swollen and the script's own
    multipliers never stack)."""
    raw = kit_raw(desc, **RESOLVE_RAW)
    if visual:
        raw['SpellVisualID_1'] = visual
    return spell(
        id=spell_id, name=name, school=school, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
        mana_cost_pct=0, range_yards=100.0, duration_ms=0,
        effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_points=0, die_sides=0,
                        implicit_target_a=TARGET_UNIT_TARGET_ENEMY, potency_excluded=_SCRIPT_EXACT)],
        spell_icon_id=icon, notes=notes, raw_overrides=raw,
    )


# --- the pool and the stain's stalker ---------------------------------------------------------------------------------

_HELPER_COLUMNS = {**KIT_HELPER, 'minlevel': HELPER_LEVEL, 'maxlevel': HELPER_LEVEL, 'rank': 0, 'unit_class': 1,
                   'type': TYPE_NOT_SPECIFIED}

charlga_pool_301891 = creature_template(NPC_POOL, 'Blood of Agamaggan', **_HELPER_COLUMNS)
creature_model(NPC_POOL, display_id=DISPLAY_POOL, scale=round(pool_scale(POOL_RADIUS), 4))

charlga_stain_301892 = creature_template(NPC_STAIN, 'Bloodstain', **_HELPER_COLUMNS)
creature_model(NPC_STAIN, display_id=DISPLAY_POOL, scale=round(pool_scale(POOL_RADIUS), 4))

# --- CH2 Chain Bolt ---------------------------------------------------------------------------------------------------

chain_bolt_220730 = _bar(
    SPELL_CHAIN_BOLT, 'Chain Bolt', School.NATURE, BOLT_CAST_MS, 'Hurls lightning that leaps to nearby enemies.',
    f'{_D8}, CH2: the stock Chain Bolt 8292\'s copy (rule 84). Every 10 s from 6 s (between her other casts) a 2.5 s '
    'bar at the player nearest a standing pool, else a random player, the tank included; the bots spread 8 yd from the '
    'target while it casts (registry tag 834, no damage). Her one kickable cast: Nature, InterruptFlags 15, silence '
    'prevention (the reward; bots priority 2, heroic 3). The stock look (V CH_BOLT, SV 36).',
    icon=_ICON_CHAIN_BOLT, visual=CH_BOLT, target=TARGET_UNIT_TARGET_ENEMY, range_yd=100.0, kickable=True,
)

chain_bolt_hit_220731 = _script_hit(
    SPELL_CHAIN_BOLT_HIT, 'Chain Bolt', School.NATURE, 'Struck by a chain of lightning.',
    f'{_D8}, CH2: the bolt\'s landing on its target: 20% (heroic 40%) of the reference row, the tank row on the tank, '
    'times her Swollen (+10% a stack) and the target\'s Boar God\'s Blood (+25% a stack). Unavoidable once cast. Exact '
    'amount from the script.', icon=_ICON_CHAIN_BOLT,
)

chain_bolt_jump_220732 = resolve_copy(
    SPELL_CHAIN_BOLT_JUMP, 'Chain Bolt', School.NATURE, 'Struck by a leaping bolt.',
    f'{_D8}, CH2: the jumps: up to 2 (one more every 2 Swollen) of the nearest players within 8 yd of the target: 20% '
    '(heroic 40%) of the reference row each, the tank row on the tank, with the same multipliers, and Weakened (tag '
    '835, the registry). Copy of the resolve spell (Nature).', icon=_ICON_CHAIN_BOLT,
)

# --- CH3 Purity -------------------------------------------------------------------------------------------------------

purity_220733 = _bar(
    SPELL_PURITY, 'Purity', School.HOLY, PURITY_CAST_MS, 'Burns stolen blood out of her enemies.',
    f'{_D8}, CH3: every 25 s from 20 s (5 s later when nobody has drunk yet) she yells (line 2) and casts this 3 s '
    'bar; as it lands every player carrying Boar God\'s Blood flares: a registry Spread 6 yd on each (tags 831, heroic '
    '843). The stock Purity 8361\'s name and icon (its immunity is gone, ruling 28). Holy and must land '
    '(InterruptFlags 0, PreventionType 0); never Nature, so a kick on Chain Bolt never locks it. V CH_PURITY_CAST '
    '(SV 154, the stock Purity 8361\'s cast).',
    icon=_ICON_PURITY, visual=CH_PURITY_CAST, target=TARGET_UNIT_CASTER, range_yd=RANGE_SELF,
)

purity_hit_220734 = resolve_copy(
    SPELL_PURITY_HIT, 'Purity', School.HOLY, 'Caught in a flare of stolen blood.',
    f'{_D8}, CH3: a drinker\'s flare on any other player within 6 yd: 30% (heroic 60%) of the reference row, the tank '
    'row on the tank, times her Swollen, and Weakened (the registry); a hit player\'s own stacks add 25% each '
    '(220735). '
    'Blood Boil 48721\'s impact (V CH_PURITY_IMPACT, SV 11117). Copy of the resolve spell (Holy).',
    icon=_ICON_PURITY, visual=CH_PURITY_IMPACT,
)

purity_burn_220735 = _script_hit(
    SPELL_PURITY_BURN, 'Purity', School.HOLY, 'The stolen blood flares.',
    f'{_D8}, CH3: the drinker\'s price as Purity lands: 5% (heroic 8%) of the reference row a stack, times her Swollen '
    '(unavoidable); also the extra 25% a stack on a carrier caught in another drinker\'s flare. V CH_PURITY_IMPACT '
    '(SV 11117). Exact amount from the script.', icon=_ICON_BLOOD, visual=CH_PURITY_IMPACT,
)

# --- CH1 Blood of Agamaggan: her drink, Swollen, Renew, her walk ------------------------------------------------------

drink_220736 = _bar(
    SPELL_DRINK, 'Drink', School.NORMAL, DRINK_CAST_MS, 'Drinks the blood of Agamaggan.',
    f'{_D8}, CH1: at a pool she stops and drinks for 2 s. Physical and must land (InterruptFlags 0, PreventionType 0). '
    'When it lands: Swollen +1 (220737), Renew (220738), the yell (line 3) and the pool is gone (heroic: a stain). A '
    'player who finishes the pool\'s 3 s dwell first takes it and her drink stops. Drink Potion 3359\'s look (V '
    'CH_DRINK, SV 147).',
    icon=_ICON_DRINK, visual=CH_DRINK, target=TARGET_UNIT_CASTER, range_yd=RANGE_SELF,
)

swollen_220737 = spell(
    id=SPELL_SWOLLEN, name='Swollen', school=School.NATURE, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=-1,
    effects=[
        Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_DONE, base_points=STACK_DAMAGE_PCT,
               die_sides=0, misc_value=_SCHOOL_MASK_ALL, implicit_target_a=TARGET_UNIT_CASTER,
               potency_excluded=_STACK_EXCLUDED),
        Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_SCALE, base_points=STACK_SCALE_PCT, die_sides=0,
               implicit_target_a=TARGET_UNIT_CASTER),
    ],
    spell_icon_id=_ICON_SWOLLEN,
    notes=f'{_D8}, CH1: a stack for every pool she drinks, for the fight (the script, DungeonKit::AddStacks; it caps '
          'normal at 5, heroic none). Per stack +10% damage dealt (every school: her melee; her script hits and the '
          'registry\'s resolve copies ignore caster modifiers, so the script multiplies Chain Bolt and Purity itself) '
          'and +10% size; every 2 stacks one more Chain Bolt jump. Not dispellable. Enlarge 8212\'s look '
          '(V CH_SWOLLEN, SV 860).',
    raw_overrides=kit_raw('Grows with every drink of the blood.', aura_text('Swollen with blood. Damage and size '
                          'increased.'), instant=True, CumulativeAura=STACK_LIMIT, SpellVisualID_1=CH_SWOLLEN,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG,
                          AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)

renew_220738 = spell(
    id=SPELL_RENEW, name='Renew', school=School.HOLY, dispel=_DISPEL_MAGIC, mechanic=0, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=RENEW_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_HEAL, base_points=0, die_sides=0,
                    amplitude=RENEW_TICK_MS, implicit_target_a=TARGET_UNIT_CASTER, potency_excluded=_RENEW_EXCLUDED)],
    spell_icon_id=_ICON_RENEW,
    notes=f'{_D8}, CH1: the stock Renew 6077\'s copy (rule 84), now cast only when her drink lands: 5% (heroic 8%) of '
          'her maximum health over 10 s, a tick every 2 s (the script\'s base point 0 is one tick; normal 760, heroic '
          '8,000). Magic: a purge or a dispel takes it (the bots\' purge entry, the reward). Ignores caster modifiers. '
          'The stock look (V CH_RENEW, SV 280).',
    raw_overrides=kit_raw('Heals her over time.', aura_text('Healing over time.'), instant=True,
                          SpellVisualID_1=CH_RENEW, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx3=ATTR3_IGNORE_CASTER_MODIFIERS, AttributesEx4=ATTR4_NO_CAST_LOG),
)

boar_gods_blood_220739 = spell(
    id=SPELL_BOAR_GODS_BLOOD, name="Boar God's Blood", school=School.NATURE, dispel=0, mechanic=0,
    attributes=ATTR0_NO_IMMUNITIES | _ATTR0_CANT_CANCEL, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=-1,
    effects=[
        Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_DONE, base_points=STACK_DAMAGE_PCT,
               die_sides=0, misc_value=_SCHOOL_MASK_ALL, implicit_target_a=TARGET_UNIT_CASTER,
               potency_excluded=_STACK_EXCLUDED),
        Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_HEALING_DONE_PERCENT, base_points=STACK_DAMAGE_PCT,
               die_sides=0, misc_value=_SCHOOL_MASK_ALL, implicit_target_a=TARGET_UNIT_CASTER,
               potency_excluded=_STACK_EXCLUDED),
    ],
    spell_icon_id=_ICON_BLOOD,
    notes=f'{_D8}, CH1: a player who stands in a pool for 3 s drinks it: a stack for the rest of the fight '
          '(the script, DungeonKit::AddStacks; its own record is the truth and the aura follows it every 3 s, '
          'rule 25). Per stack +10% damage and +10% healing done; the price: Burning Blood (220740) 1.5% (heroic '
          '2.5%) of the reference row every 3 s a stack, and Chain Bolt and Purity 25% harder a stack. The player '
          'cannot cancel it; it ends with the fight. Blood Boil\'s State (V CH_DRUNK, SV 15286).',
    raw_overrides=kit_raw("Drinks the Boar God's blood.", aura_text('The blood of Agamaggan burns in your veins. '
                          'Damage and healing increased; the blood burns you, and Chain Bolt and Purity hurt you '
                          'more.'), instant=True, CumulativeAura=STACK_LIMIT, SpellVisualID_1=CH_DRUNK,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG,
                          AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)

blood_burn_220740 = _script_hit(
    SPELL_BLOOD_BURN, 'Burning Blood', School.FIRE, "The Boar God's blood burns.",
    f'{_D8}, CH1: every 3 s each player with Boar God\'s Blood: 1.5% (heroic 2.5%) of the reference row a stack, the '
    'tank row on the tank. Unavoidable, no Weakened (the healer\'s check). Fire, so armor never bends it. Exact amount '
    'from the script.', icon=_ICON_BLOOD,
)

thirst_220741 = spell(
    id=SPELL_THIRST, name='Thirst', school=School.NATURE, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0, die_sides=0,
                    implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_DRINK,
    notes=f'{_D8}, CH1: on her from the moment she sets out for a pool to her arrival (the script removes it). No '
          'effect of its own: the bots\' boss data spends slows on her only while she wears it (ControlEntry '
          'WhileAura; immunity 1978 lets snares land). Not dispellable.',
    raw_overrides=kit_raw('Walks to the blood.', aura_text('Walking to the blood of Agamaggan.'), instant=True,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG,
                          AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)

# --- CH4 heroic: Bloodstain, Stir the Blood ---------------------------------------------------------------------------

stain_hit_220742 = resolve_copy(
    SPELL_STAIN_HIT, 'Bloodstain', School.NATURE, 'Standing in spilled blood.',
    f'{_D8}, CH4 (heroic): every drink leaves a 3 yd stain for the fight (one PuddleField, tag 840): 20% of the '
    'reference row a second to every player inside, the tank row on the tank. Players only, no Weakened (lingering). '
    'Copy of the resolve spell (Nature).', icon=_ICON_BLOOD,
)

stir_220743 = _bar(
    SPELL_STIR, 'Stir the Blood', School.NORMAL, STIR_CAST_MS, 'Stirs the spilled blood.',
    f'{_D8}, CH4 (heroic): every 20 s from 15 s, a 2 s bar; a 5 yd registry Zone on every stain (tag 842). Physical '
    'and must land (InterruptFlags 0, PreventionType 0). The stock Blood Heal 36476\'s look (SV 8508: red '
    'Bloodlust hands while she stirs, a bloody burst on her at the landing); the splash on each stain is 220745.',
    icon=_ICON_BLOOD, visual=STIR_CAST_VISUAL, target=TARGET_UNIT_CASTER, range_yd=RANGE_SELF,
)

stir_hit_220744 = resolve_copy(
    SPELL_STIR_HIT, 'Stir the Blood', School.NATURE, 'Caught in a splash of blood.',
    f'{_D8}, CH4 (heroic): a stain\'s splash: 50% of the reference row to everyone within 5 yd, the tank row on the '
    'tank, and Weakened (tag 842 from Stir, 841 when a Purity flare touched the stain). Two splashes, two hits. '
    'Copy of the resolve spell (Nature).', icon=_ICON_BLOOD,
)

splash_look_220745 = self_visual(
    SPELL_SPLASH_LOOK, 'Blood Splash', CH_SPLASH,
    f'{_D8}, CH4 (heroic): the splash on a stain\'s stalker as Stir the Blood lands or a flare sets it off '
    '(V CH_SPLASH, SV 15253, the blood rain impact). Visual only.', icon=_ICON_BLOOD, school=School.NATURE,
)
