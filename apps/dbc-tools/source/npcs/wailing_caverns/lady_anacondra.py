"""
Wailing Caverns build D1, Lady Anacondra (3671) (.agents/plans/wailing-caverns-build/wailing-caverns-build.HANDOFF.md
s3.5 D1 digest and the kick table, s3.6, s3.8, s3.9 row 2, s3.10 AN, s7 #21 A, #22 A, #28 A, #29 A, #30 (j) A; build
spec docs/dungeons/wailing-caverns-rework.md "## Lady Anacondra"). WP-D1 owns this file: its spells (the slice
219470-219519, kSpellsAnacondra of modules/mod-dungeon-bosses src/WailingCaverns/WailingCavernsRework.h; the C++ names
are AnacondraLogic.h AnacondraSpells, pinned both sides by tests/wailing_caverns_anacondra_test.cpp and
lib/test_wailing_caverns_anacondra.py), its helpers 301765-301766 and the binding below. Her texts and the dream seed's
GO template are the core SQL rev rev_lady_anacondra_wailing_caverns.sql; S0's rev drops her stock SmartAI.

- 3671 Lady Anacondra: WP-S0's binding (boss_columns: boss_lady_anacondra_rework, SmartAI off, HealthModifier 64.67 =
  28,003 on the level 20 paladin base 433, stun immunity 1977, INSTANCE_BIND with both assist flags, detection 12),
  unchanged: the DamageModifier stays stock (s3.6). Heroic 420,000 is WP-H's override. Her kneel
  (creature_template_addon bytes1 8, aura 13236) stays in the data: the script clears it at the pull and restores it
  at home (s7 #30 (j) A).
- 301765 Dream Seed: a seed's invisible anchor in the dream (phase 2, set by the script): the bots' held one-seat Soak
  (DungeonKit::DwellSoaks) sits on it, and it casts the stomp's look. KIT_HELPER; no script, no heroic template.
- 301766 Bramble Patch: a patch's ground look, the nature disc (V: SHIPPED_NATURE_DISC_DISPLAY 90850) the script scales
  to the patch's radius (DiscScale = radius / 4.8) and puts in phase 3 (normal) or 1 and 2 (heroic: the dream's 5 yd
  wider). KIT_HELPER; no script, no heroic template.

Spells. Registry hits are dungeon copies of the mod-boss-mechanics resolve spell (Nature). The kick table (s7 #28 A):
Healing Touch is her one kickable cast (Nature, InterruptFlags 15, silence); Lightning Bolt (Nature) and Druid's Slumber
(Shadow, the stock school) are InterruptFlags 0 and PreventionType 0, so a kick or a silence never stops them; the
Slumber's Shadow school never shares the kick's Nature lockout (rule 26, rule 83). No debuff of hers is dispellable.

  219470  Sow                  AN1 the 5 yd landing: resolve copy
  219471  Bramble Patch        AN2 a patch's tick: resolve copy
  219472  Bramble Patch        AN2 the 50% slow rider, 2 s, renewed by every tick that hits
  219473  Thorn Volley         AN3 the volley at every landing: resolve copy
  219474  Thorns in the Garden AN4 her wreath: a damage shield (the amount by script), SV 7460 (never SV 201)
  219475  Lightning Bolt       AN5 the 3 s bar at her victim (a copy of 9532: SV 173); not kickable
  219476  Lightning Bolt       AN5 its hit: resolve copy
  219477  Healing Touch        AN6 the 2.5 s kickable heal on herself (a copy of 5187: SV 58; the amount by script)
  219478  Druid's Slumber      AN7 the 2.5 s portal bar (Shadow, never kickable; SV 87, cast hands only)
  219479  Sprout               AN7 a sprout's 5 yd landing: resolve copy
  219480  Seed Stomp           look: a seed stomped (SV 12200, DW_STOMP) on its anchor
  219481  Sow                  look: the roots at a landing (SV 838, AN_LAND) on the patch's disc
  219482  Thorn Volley         look: the volley's missiles (SV 6159, AN_VOLLEY) on her
  219483-219519 spare.
"""

from lib.dsl import RANGE_SELF, Effect, EffectType, School
from lib.dsl.dungeon_kit import (
    ATTR1_NO_REDIRECTION,
    ATTR1_NO_REFLECTION,
    ATTR1_NO_THREAT,
    self_visual,
    standing_in_it,
)
from lib.dsl.registry import creature_model, creature_template, creature_template_columns, spell

from ._common import (
    ATTR0_NO_IMMUNITIES,
    ATTR3_IGNORE_CASTER_MODIFIERS,
    ATTR4_NO_CAST_LOG,
    KIT_HELPER,
    TARGET_UNIT_CASTER,
    boss_binding,
    kit_raw,
    resolve_copy,
)
from ._visuals import (
    AN_BOLT,
    AN_HEAL,
    AN_LAND,
    AN_SLUMBER,
    AN_THORNS,
    AN_VOLLEY,
    DISPLAY_INVISIBLE_STALKER,
    DW_STOMP,
    SHIPPED_NATURE_DISC_DISPLAY,
)

_D1 = 'Wailing Caverns build WP-D1 (Lady Anacondra)'

# --- constants (AnacondraLogic.h; lib/test_wailing_caverns_anacondra.py pins each against the header) -----------------

ANACONDRA = 3671
DREAM_SEED = 301765                 # NPC_DREAM_SEED
BRAMBLE_PATCH = 301766              # NPC_BRAMBLE_PATCH
GO_DREAM_SEED = 301545              # the rev's gameobject_template (GODI 6946 at size 1.5)
HELPER_LEVEL = 20

SPELL_SOW = 219470
SPELL_BRAMBLE_PATCH = 219471
SPELL_BRAMBLE_SLOW = 219472
SPELL_THORN_VOLLEY = 219473
SPELL_THORNS_IN_THE_GARDEN = 219474
SPELL_LIGHTNING_BOLT = 219475
SPELL_LIGHTNING_BOLT_HIT = 219476
SPELL_HEALING_TOUCH = 219477
SPELL_DRUIDS_SLUMBER = 219478
SPELL_SPROUT = 219479
SPELL_SEED_STOMP = 219480
SPELL_SOW_LAND = 219481
SPELL_VOLLEY_LOOK = 219482
ANACONDRA_SPELLS = (219470, 219519)     # WailingCavernsRework.h kSpellsAnacondra

BOLT_CAST_MS = 3000                 # Tune::kBoltCastMs
HEAL_CAST_MS = 2500                 # Tune::kHealCastMs
SLUMBER_CAST_MS = 2500              # Tune::kSlumberCastMs
PATCH_SLOW_PCT = 50                 # Tune::kPatchSlowPct
SLOW_RIDER_MS = 2000                # outlasts the 1 s tick, ends soon after stepping out
BOLT_RANGE_YD = 40.0

_INTERRUPT_FLAGS_KICKABLE = 15      # movement, pushback, interrupt, auto attack (the stock 5187 / 9532 value)
_PREVENTION_SILENCE = 1
_TARGET_UNIT_TARGET_ENEMY = 6
_AURA_DAMAGE_SHIELD = 15            # SPELL_AURA_DAMAGE_SHIELD: a melee attacker takes the amount
_ATTR2_DO_NOT_RESET_COMBAT_TIMERS = 0x00020000  # a finished cast leaves her swing timer alone (s3.5)
_SCRIPT_EXACT = 'the boss script sets the exact amount (a percent of the reference row or of her own health)'

# Stock icons (Spell.dbc SpellIconID of the named spell, read from the stock client 2026-12-08)
_ICON_LIGHTNING_BOLT = 62           # Lightning Bolt 9532
_ICON_HEALING_TOUCH = 962           # Healing Touch 5187
_ICON_SLUMBER = 44                  # Druid's Slumber 8040 (school Shadow in stock)
_ICON_THORNS = 53                   # Thorns 467 / Thorns Aura 8148
_ICON_ROOTS = 20                    # Entangling Roots 339, Grasping Vines 8142
_ICON_SEED = 1634                   # Seed Pod 48082

_RAW_BAR = dict(
    AttributesEx=ATTR1_NO_THREAT | ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION,
    AttributesEx2=_ATTR2_DO_NOT_RESET_COMBAT_TIMERS,
    AttributesEx4=ATTR4_NO_CAST_LOG,
)

# --- the creatures ---------------------------------------------------------------------------------------------------

lady_anacondra_3671 = creature_template_columns(ANACONDRA, **boss_binding(ANACONDRA))

dream_seed_301765 = creature_template(
    DREAM_SEED, 'Dream Seed', **{**KIT_HELPER, 'minlevel': HELPER_LEVEL, 'maxlevel': HELPER_LEVEL, 'rank': 0,
                                 'unit_class': 1},
)
creature_model(DREAM_SEED, display_id=DISPLAY_INVISIBLE_STALKER)

bramble_patch_301766 = creature_template(
    BRAMBLE_PATCH, 'Bramble Patch', **{**KIT_HELPER, 'minlevel': HELPER_LEVEL, 'maxlevel': HELPER_LEVEL, 'rank': 0,
                                       'unit_class': 1},
)
creature_model(BRAMBLE_PATCH, display_id=SHIPPED_NATURE_DISC_DISPLAY)


# --- helpers ---------------------------------------------------------------------------------------------------------

def _must_land_bar(spell_id: int, name: str, school: School, cast_ms: int, desc: str, notes: str, *, icon: int,
                   visual: int, target: int = TARGET_UNIT_CASTER, range_yd: float = RANGE_SELF):
    """A bar that must land (s7 #28 A, rule 83): InterruptFlags 0 and PreventionType 0, so neither a kick nor a
    silence stops it; DefenseType 0 (no haste shortens it against its registry timing); no effect of its own (the
    script lands the mechanic at its end); her swing timer is left alone."""
    raw = kit_raw(desc, InterruptFlags=0, PreventionType=0, DefenseType=0, SpellVisualID_1=visual, **_RAW_BAR)
    return spell(
        id=spell_id, name=name, school=school, dispel=0, mechanic=0, cast_time_ms=cast_ms, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=range_yd, duration_ms=0,
        effects=[Effect(type=EffectType.DUMMY, implicit_target_a=target)],
        spell_icon_id=icon, notes=notes, raw_overrides=raw,
    )


# --- AN1 Sow and AN2 the patches -------------------------------------------------------------------------------------

sow_219470 = resolve_copy(
    SPELL_SOW, 'Sow', School.NATURE, 'Roots break the ground beneath you.',
    f'{_D1}, AN1: a 5 yd circle, 2 s of warning (registry tag 650, awake only: rule 78): normal every 10 s from 5 s, '
    'alternating a random awake player\'s feet (the tank included) and her own; heroic every 20 s from 10 s at her own '
    'feet only. 20% (heroic 50%) of the reference row, the tank row on the tank, and Weakened. A Bramble Patch stays '
    'where it lands and a Thorn Volley goes out. A copy of the resolve spell (Nature).',
    icon=_ICON_ROOTS)

bramble_patch_219471 = resolve_copy(
    SPELL_BRAMBLE_PATCH, 'Bramble Patch', School.NATURE, 'Thorned brambles tear at you.',
    f'{_D1}, AN2: a persistent 5 yd zone at every landing, ticking each second: 5% (heroic 20%), the tank row on the '
    'tank, no Weakened (tag 651). Normal: both worlds (phase 3), at most 12 (the oldest withers). Heroic: Overgrowth, '
    '+1 yd per 15 s of its own (s7 #22 A) and +2 yd at each Healing Touch she lands, no cap; the waking zone at its '
    'radius (phase 1) and the dream\'s 5 yd wider (tag 652, phase 2). A copy of the resolve spell (Nature).',
    icon=_ICON_ROOTS)

bramble_slow_219472 = standing_in_it(
    SPELL_BRAMBLE_SLOW,
    f'{_D1}, AN2: the patch\'s 50% slow, cast on every unit a tick hits (the registry\'s rider), 2 s, so it ends soon '
    'after the player steps out. Snare, no dispel.',
    name='Bramble Patch', slow_pct=PATCH_SLOW_PCT, duration_ms=SLOW_RIDER_MS,
    desc='Brambles slow your movement. Lasts $d.', aura_desc='Movement slowed by brambles.')

# --- AN3 Thorn Volley ------------------------------------------------------------------------------------------------

thorn_volley_219473 = resolve_copy(
    SPELL_THORN_VOLLEY, 'Thorn Volley', School.NATURE, 'A volley of thorns lashes out.',
    f'{_D1}, AN3: at every Sow or sprout landing, every player of the fight in either world (her dreamers too: U5 B, '
    'HANDOFF s10 batch 1) takes 5% (heroic 8%) of the reference row, the tank row on the tank, unavoidable, no '
    'Weakened (tag 653; the kit\'s RegistryHit shape in both worlds). A copy of the resolve spell (Nature).',
    icon=_ICON_THORNS)

volley_look_219482 = self_visual(
    SPELL_VOLLEY_LOOK, 'Thorn Volley', AN_VOLLEY,
    f'{_D1}, AN3: the volley\'s look on her (V: AN_VOLLEY, SV 6159). Look only: the registry hit owns the damage.',
    icon=_ICON_THORNS, school=School.NATURE)

# --- AN4 Thorns in the Garden ----------------------------------------------------------------------------------------

thorns_in_the_garden_219474 = spell(
    id=SPELL_THORNS_IN_THE_GARDEN, name='Thorns in the Garden', school=School.NATURE, dispel=0, mechanic=0,
    attributes=ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=_AURA_DAMAGE_SHIELD, base_points=0, die_sides=0,
                    implicit_target_a=TARGET_UNIT_CASTER, potency_excluded=_SCRIPT_EXACT)],
    spell_icon_id=_ICON_THORNS,
    notes=f'{_D1}, AN4: while she stands in a Bramble Patch (its waking radius) she wears this: a damage shield, each '
          'melee attacker takes 3% (heroic 6%) of the non-tank reference row a hit (the script casts it with that '
          'amount, 39 / 247), and her Lightning Bolt hits 50% (heroic 100%) harder. Removed when she leaves the '
          'patches. '
          'Not dispellable or purgeable (the kick table: none). V: AN_THORNS, Thorns 25777\'s lasting SV 7460, never '
          'Thorns 467\'s SV 201 (WRONG as a lasting wreath).',
    raw_overrides=kit_raw('Thorns wreathe her while she stands in her brambles.',
                          'Attackers take Nature damage.', instant=True, SpellVisualID_1=AN_THORNS,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

# --- AN5 Lightning Bolt ----------------------------------------------------------------------------------------------

lightning_bolt_219475 = _must_land_bar(
    SPELL_LIGHTNING_BOLT, 'Lightning Bolt', School.NATURE, BOLT_CAST_MS, 'Hurls a bolt of lightning at an enemy.',
    f'{_D1}, AN5: a copy of 9532 (rule 84): a 3 s bar at her victim (a player), from 2 s and every 6 s from a cast\'s '
    'start, between her other bars; she melees between casts. Not kickable (s7 #28 A: Healing Touch is her one kick): '
    'InterruptFlags 0, so a kick never stops it. Landed, the script hits the target with 219476. SV 173 (AN_BOLT).',
    icon=_ICON_LIGHTNING_BOLT, visual=AN_BOLT, target=_TARGET_UNIT_TARGET_ENEMY, range_yd=BOLT_RANGE_YD)

lightning_bolt_hit_219476 = resolve_copy(
    SPELL_LIGHTNING_BOLT_HIT, 'Lightning Bolt', School.NATURE, 'A bolt of lightning strikes you.',
    f'{_D1}, AN5: the landed bolt: 8% (heroic 16%) of the tank row on the tank (s7 #29 A, a guess retuned after the '
    'clears), the non-tank row on anyone else, x1.5 (heroic x2) while she wears Thorns in the Garden, no Weakened (tag '
    '656). A copy of the resolve spell (Nature).',
    icon=_ICON_LIGHTNING_BOLT)

# --- AN6 Healing Touch -----------------------------------------------------------------------------------------------

healing_touch_219477 = spell(
    id=SPELL_HEALING_TOUCH, name='Healing Touch', school=School.NATURE, dispel=0, mechanic=0, cast_time_ms=HEAL_CAST_MS,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=0,
    effects=[Effect(type=EffectType.HEAL, base_points=0, die_sides=0, implicit_target_a=TARGET_UNIT_CASTER,
                    potency_excluded=_SCRIPT_EXACT)],
    spell_icon_id=_ICON_HEALING_TOUCH,
    notes=f'{_D1}, AN6: a copy of 5187 (rule 84): from 12 s every 20 s, a 2.5 s bar on herself; landed, she heals 5% '
          '(heroic 10%) of her max health (the script casts it with the amount) and on heroic every patch grows 2 yd. '
          'Kickable (InterruptFlags 15, silence) and on the descriptor\'s interrupt list (priority 1): normal a '
          'reward, '
          'heroic expected (s7 #28 A). Nature: a kick locks her Lightning Bolt too, never Druid\'s Slumber (Shadow). '
          'DefenseType 0; IGNORE_CASTER_MODIFIERS (the amount is exact). SV 58 (AN_HEAL).',
    raw_overrides=kit_raw('Heals the caster.', InterruptFlags=_INTERRUPT_FLAGS_KICKABLE,
                          PreventionType=_PREVENTION_SILENCE, DefenseType=0, SpellVisualID_1=AN_HEAL,
                          AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx2=_ATTR2_DO_NOT_RESET_COMBAT_TIMERS,
                          AttributesEx3=ATTR3_IGNORE_CASTER_MODIFIERS, AttributesEx4=ATTR4_NO_CAST_LOG),
)

# --- AN7 Druid's Slumber, the seeds and the sprouts ------------------------------------------------------------------

druids_slumber_219478 = _must_land_bar(
    SPELL_DRUIDS_SLUMBER, "Druid's Slumber", School.SHADOW, SLUMBER_CAST_MS, 'Opens a door into the dream.',
    f'{_D1}, AN7: a copy of 8040 (rule 84) that sleeps nobody: the 2.5 s bar with her emote and yell (lines 1 and 2); '
    'at its end the Dream Portal opens near her (the kit\'s DreamFight, FangLordDream.h: normal 1 place from 20 s, '
    'heroic 2 from 15 s, every 30 s; open 10 s). Never interruptible (rule 83, ruling 14): InterruptFlags 0, '
    'PreventionType 0, and Shadow (the stock school), so Healing Touch\'s Nature lockout never touches it (rule 26). '
    'SV 87 (AN_SLUMBER: cast hands only, never a State on her).',
    icon=_ICON_SLUMBER, visual=AN_SLUMBER)

sprout_219479 = resolve_copy(
    SPELL_SPROUT, 'Sprout', School.NATURE, 'A seed from the dream takes root beneath you.',
    f'{_D1}, AN7: a seed left in the dream takes root in the waking world: a 5 yd circle at the seed\'s spot, 2 s '
    '(heroic 1.5 s) of warning (tag 655, awake only), 20% (heroic 50%), the tank row on the tank, and Weakened; then a '
    'Bramble Patch and a Thorn Volley. A dreamer\'s seeds sprout when the dream\'s limit (12 / 10 s) or any unclean '
    'wake '
    'ends it; a portal place nobody took sprouts its whole set at the close. Also the hard mode\'s garden echo '
    '(AnacondraLogic.h kGardenEcho, D9H). A copy of the resolve spell (Nature).',
    icon=_ICON_SEED)

seed_stomp_219480 = self_visual(
    SPELL_SEED_STOMP, 'Seed Stomp', DW_STOMP,
    f'{_D1}, AN7: a dream seed stomped, cast by its Dream Seed anchor 301765 in the dream (V: DW_STOMP, SV 12200). '
    'Look only.',
    icon=_ICON_SEED, school=School.NATURE)

sow_land_219481 = self_visual(
    SPELL_SOW_LAND, 'Sow', AN_LAND,
    f'{_D1}, AN1 / AN7: the roots bursting from a landing, cast by the patch\'s disc 301766 (V: AN_LAND, Grasping '
    'Vines\' SV 838). Look only.',
    icon=_ICON_ROOTS, school=School.NATURE)
