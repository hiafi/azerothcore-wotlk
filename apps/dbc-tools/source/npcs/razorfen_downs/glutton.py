"""
Razorfen Downs build D4, Glutton (8567), normal and heroic (.agents/plans/razorfen-downs-build/razorfen-downs-build
.HANDOFF.md s3.5 D4, rules 116 and 117, s3.6, s3.9 row 6, s7 #11 A, #24 B, #32 A, #34 A; build spec
docs/dungeons/razorfen-downs-rework.md "Glutton"). WP-D4 owns this file: its spells sit in 221820-221879, its
creatures in 301982-301987 (modules/mod-dungeon-bosses src/RazorfenDowns/RazorfenDownsRework.h); GluttonLogic.h names
the same ids at the same offsets (lib/test_razorfen_downs_glutton.py pins both sides).

- 8567 Glutton: WP-S0's binding below (boss_binding: the boss script, SmartAI off (the S0 rev drops the stock rows), the
  s3.6 normal HealthModifier, immunity 1977, INSTANCE_BIND with both assist flags, detection 12): warrior 37 base 1,336
  x 92.815 = 124,001; the stock DamageModifier, BaseAttackTime 2800, level and faction 152 stay. D4 adds nothing to
  the row: one creature_template_columns call per entry.
- 301982-301986 the corpses (Quilguard, Frostweaver, Tomb Fiend, Ghoul, Boar): KIT_HELPER units (not selectable, not
  attackable, no XP, no loot) wearing V's corpse displays; the script lays them on stand state DEAD (s7 #32 A; the
  dies-on-spawn fallback is the script's, no data change). No heroic templates (scenery nobody targets).
- 301987 Bile: a Bile pool's stalker (invisible), wearing the goo for the fight.

Spells. Every number a hit carries is a percent of the reference row (the tank row on the tank): the registry's
resolve copies set it per target, the script hits by CastCustomSpell (base point 0, DungeonKit::RefFlatOn). Nothing
here carries a damage number. The kick table (s3.5): none. Frost Breath is the one bar, must land (InterruptFlags 0,
PreventionType 0). No dispel (Dispel 0 everywhere).

  221820  Disease Cloud      the fog on him from his reset (V GL_CLOUD, SV 90558, 6 yd)
  221821  Disease Cloud      every 3 s within 5 yd (script hit, Nature)
  221822  Feeding            the 4 s meal on him (V GL_MEAL, SV 5724)
  221823  On the Menu        the bite's mark on its player (the pre-heal aura, P8)
  221824  Bite               the bite (script hit, Physical)
  221825  Fattened           heroic: +10% damage done a stack, no cap
  221826  Bile               the vomit at the carrier as it lands (V ID_BILE, SV 2619)
  221827  Bile               the landing: resolve copy (Nature)
  221828  Bile Pool          the pool's ticks: resolve copy (Nature)
  221829  Bile Pool          the goo on the pool's stalker (V ID_BILE_POOL_STATE, SV 90343; never SV 118)
  221830  Gore               the lane: resolve copy (Physical)
  221831  Gore               the run on him (V TK_CHARGE, SV 867)
  221832  Frost Breath       the 2 s bar (Frost, must land; V GL_BREATH, SV 632)
  221833  Frost Breath       the frontal: resolve copy (Frost)
  221834  Venom Spit         the spit at its player (V GL_SPIT, SV 809)
  221835  Venom Spit         the circle: resolve copy (Nature)
  221836  Ravenous           +30% attack speed a stack (V GL_RAVENOUS, SV 870)
  221837  Thick Hide         15% less damage taken a stack (V GL_THICK_HIDE, SV 90956)
  221838  Bile               the mark on Bile's carrier for the carry
  221839-221879 spare.

Visual ids are WP-V's (._visuals; every look is unconfirmed until seen in game).
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import (
    ATTR0_DO_NOT_DISPLAY,
    ATTR0_DO_NOT_LOG,
    ATTR1_NO_THREAT,
    RESOLVE_RAW,
    TARGET_UNIT_TARGET_ENEMY,
)
from lib.dsl.registry import creature_model, creature_template, creature_template_columns, spell

from ._common import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR0_NO_IMMUNITIES,
    ATTR4_NO_CAST_LOG,
    KIT_HELPER,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    TYPE_NOT_SPECIFIED,
    aura_text,
    boss_binding,
    boss_emote,
    cast_bar,
    kit_raw,
    resolve_copy,
    self_visual,
    yell,
)
from ._visuals import (
    DISPLAY_CORPSE_BOAR,
    DISPLAY_CORPSE_FROSTWEAVER,
    DISPLAY_CORPSE_GHOUL,
    DISPLAY_CORPSE_QUILGUARD,
    DISPLAY_CORPSE_TOMB_FIEND,
    DISPLAY_INVISIBLE_STALKER,
    GL_BREATH,
    GL_CLOUD,
    GL_MEAL,
    GL_RAVENOUS,
    GL_SPIT,
    GL_THICK_HIDE,
    ID_BILE,
    ID_BILE_POOL_STATE,
    TK_CHARGE,
)

GLUTTON = 8567

glutton_8567 = creature_template_columns(GLUTTON, **boss_binding(GLUTTON))

_D4 = 'Razorfen Downs build WP-D4 (Glutton)'

# --- ids (GluttonLogic.h GluttonSpells: kSpellSlice.first + n) --------------------------------------------------------

SPELL_DISEASE_CLOUD_LOOK = 221820
SPELL_DISEASE_CLOUD_HIT = 221821
SPELL_MEAL_LOOK = 221822
SPELL_ON_THE_MENU = 221823
SPELL_BITE = 221824
SPELL_FATTENED = 221825
SPELL_BILE_LOOK = 221826
SPELL_BILE_HIT = 221827
SPELL_BILE_POOL_HIT = 221828
SPELL_BILE_POOL_LOOK = 221829
SPELL_GORE_HIT = 221830
SPELL_GORE_LOOK = 221831
SPELL_FROST_BREATH = 221832
SPELL_FROST_BREATH_HIT = 221833
SPELL_VENOM_SPIT_LOOK = 221834
SPELL_VENOM_SPIT_HIT = 221835
SPELL_RAVENOUS = 221836
SPELL_THICK_HIDE = 221837
SPELL_BILE_MARK = 221838
SPELLS_USED = 19

NPC_CORPSE_QUILGUARD = 301982
NPC_CORPSE_FROSTWEAVER = 301983
NPC_CORPSE_TOMB_FIEND = 301984
NPC_CORPSE_GHOUL = 301985
NPC_CORPSE_BOAR = 301986
NPC_GLUTTON_BILE_STALKER = 301987
HELPER_LEVEL = 37

# --- numbers (GluttonLogic.h Tune; the DT test pins them) -------------------------------------------------------------

BREATH_CAST_MS = 2000               # Tune::kBreathCastMs
FATTENED_PCT = 10                   # Tune::kFattenedPct
RAVENOUS_PCT = 30                   # Tune::kRavenousPct
THICK_HIDE_PCT = 15                 # Tune::kThickHidePct
ON_THE_MENU_MS = 4000               # outlasts the 3 s warning (Tune::kFeedWarnMs); the bite takes it off
BILE_MARK_MS = 3000                 # outlasts the 2 s carry (Tune::kBileCarryMs); the landing takes it off
STACK_LIMIT = 255                   # CumulativeAura: the client's counter (no design cap, ruling 20)
SCHOOL_MASK_ALL = 127

_SCRIPT_EXACT = f'{_D4}: an exact amount from the script (CastCustomSpell base point 0, RefFlatOn)'
_FIXED_PCT = f'{_D4}: a flat percent of a stat, not a damage or heal value'

# Icons of the stock spells each one stands in for (stock Spell.dbc SpellIconID, read 2026-12-12).
_ICON_CLOUD = 263                   # Disease Cloud 12627
_ICON_MEAL = 146                    # Cannibalize 20578
_ICON_BITE = 1680                   # Bite 17253
_ICON_BILE = 636                    # Bile Vomit 27807
_ICON_GORE = 147                    # Gore 4102
_ICON_BREATH = 193                  # Frost Breath 3129
_ICON_SPIT = 68                     # Venom Spit 6917
_ICON_RAVENOUS = 95                 # Frenzy 12795
_ICON_THICK_HIDE = 1558             # Thick Hide 16929

# --- texts (rule 99: yells type 14, boss emotes type 41; hand SQL in rev_glutton_razorfen_downs.sql, rendered by
# _common.creature_text_sql(GLUTTON, TEXTS, TEXT_COMMENT); GluttonLogic.h GluttonTexts names the groups). Groups 0 and
# 1 are the stock yells (sound 5823, 5824), untouched; 2 and 3 keep the stock text as boss emotes. --------------------

TEXT_COMMENT = 'Glutton (Razorfen Downs build D4)'
TEXTS = [
    boss_emote(2, '%s is getting hungry!'),
    boss_emote(3, '%s is getting VERY hungry!'),
    boss_emote(4, '%s eats the dead quilguard.'),
    boss_emote(5, '%s eats the dead frostweaver.'),
    boss_emote(6, '%s eats the dead tomb fiend.'),
    boss_emote(7, '%s eats the dead ghoul.'),
    boss_emote(8, '%s eats the dead boar.'),
    boss_emote(9, '%s looks at $n hungrily...'),
    yell(10, 'Me eat you now!'),
    boss_emote(11, '%s vomits bile at $n!'),
]


# --- helpers ----------------------------------------------------------------------------------------------------------

def _script_hit(spell_id: int, name: str, school: School, desc: str, notes: str, *, icon: int):
    """A hit whose amount the script sets (CastCustomSpell base point 0, DieSides 0: exact; RefFlatOn of the reference
    row, the tank row on the tank) with the resolve attribute set: no active defense, no redirection or reflection,
    no threat, cannot crit, always hits, ignores line of sight and caster modifiers."""
    return spell(
        id=spell_id, name=name, school=school, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
        mana_cost_pct=0, range_yards=100.0, duration_ms=0,
        effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_points=0, die_sides=0,
                        implicit_target_a=TARGET_UNIT_TARGET_ENEMY, potency_excluded=_SCRIPT_EXACT)],
        spell_icon_id=icon, notes=notes, raw_overrides=kit_raw(desc, **RESOLVE_RAW),
    )


def _worn_look(spell_id: int, name: str, visual: int, notes: str, *, icon: int, school: School = School.NATURE):
    """A look a unit wears on itself until the script removes it (duration -1, DUMMY aura, no handler): the State kit
    draws on the unit. Hidden from the log and the aura bar."""
    return spell(
        id=spell_id, name=name, school=school, dispel=0, mechanic=0,
        attributes=ATTR0_DO_NOT_DISPLAY | ATTR0_DO_NOT_LOG | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=-1,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0, die_sides=0,
                        implicit_target_a=TARGET_UNIT_CASTER)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(instant=True, SpellVisualID_1=visual, AttributesEx=ATTR1_NO_THREAT,
                              AttributesEx4=ATTR4_NO_CAST_LOG),
    )


def _aimed_look(spell_id: int, name: str, visual: int, notes: str, *, icon: int, school: School = School.NATURE):
    """Visual only, aimed: an instant DUMMY (no handler) he casts at a player, triggered (the missile or the stream
    from him to them). DO_NOT_DISPLAY | DO_NOT_LOG, no threat."""
    return spell(
        id=spell_id, name=name, school=school, dispel=0, mechanic=0,
        attributes=ATTR0_DO_NOT_DISPLAY | ATTR0_DO_NOT_LOG, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
        mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
        effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_TARGET_ANY)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(instant=True, SpellVisualID_1=visual, AttributesEx=ATTR1_NO_THREAT,
                              AttributesEx4=ATTR4_NO_CAST_LOG),
    )


def _mark(spell_id: int, name: str, duration_ms: int, desc: str, aura_desc: str, notes: str, *, icon: int):
    """A harmless debuff on a player (DUMMY, no handler) the bots read; the script puts it on and takes it off."""
    return spell(
        id=spell_id, name=name, school=School.NATURE, dispel=0, mechanic=0,
        attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
        mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=duration_ms,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0, die_sides=0,
                        implicit_target_a=TARGET_UNIT_TARGET_ANY)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(desc, aura_text(aura_desc), CastingTimeIndex=1, AttributesEx=ATTR1_NO_THREAT,
                              AttributesEx4=ATTR4_NO_CAST_LOG),
    )


def _stacking_buff(spell_id: int, name: str, aura: AuraType, value: int, misc: int, desc: str, aura_desc: str,
                   notes: str, *, icon: int, visual: int = 0):
    """A buff on him for the fight, one stack a meal (or a bite): the aura's value times the stacks (CumulativeAura
    255, no design cap). Not dispellable; removed on his reset, evade or death."""
    raw = kit_raw(desc, aura_text(aura_desc), instant=True, CumulativeAura=STACK_LIMIT, AttributesEx=ATTR1_NO_THREAT,
                  AttributesEx4=ATTR4_NO_CAST_LOG)
    if visual:
        raw['SpellVisualID_1'] = visual
    return spell(
        id=spell_id, name=name, school=School.NORMAL, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
        cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
        duration_ms=-1,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=aura, base_points=value, die_sides=0,
                        misc_value=misc, implicit_target_a=TARGET_UNIT_CASTER, potency_excluded=_FIXED_PCT)],
        spell_icon_id=icon, notes=notes, raw_overrides=raw,
    )


# --- the corpses and the Bile stalker ---------------------------------------------------------------------------------

_HELPER = {**KIT_HELPER, 'minlevel': HELPER_LEVEL, 'maxlevel': HELPER_LEVEL, 'rank': 0, 'unit_class': 1,
           'type': TYPE_NOT_SPECIFIED}

glutton_corpse_quilguard_301982 = creature_template(NPC_CORPSE_QUILGUARD, 'Quilguard Corpse', **_HELPER)
creature_model(NPC_CORPSE_QUILGUARD, display_id=DISPLAY_CORPSE_QUILGUARD)

glutton_corpse_frostweaver_301983 = creature_template(NPC_CORPSE_FROSTWEAVER, 'Frostweaver Corpse', **_HELPER)
creature_model(NPC_CORPSE_FROSTWEAVER, display_id=DISPLAY_CORPSE_FROSTWEAVER)

glutton_corpse_tomb_fiend_301984 = creature_template(NPC_CORPSE_TOMB_FIEND, 'Tomb Fiend Corpse', **_HELPER)
creature_model(NPC_CORPSE_TOMB_FIEND, display_id=DISPLAY_CORPSE_TOMB_FIEND)

glutton_corpse_ghoul_301985 = creature_template(NPC_CORPSE_GHOUL, 'Ghoul Corpse', **_HELPER)
creature_model(NPC_CORPSE_GHOUL, display_id=DISPLAY_CORPSE_GHOUL)

glutton_corpse_boar_301986 = creature_template(NPC_CORPSE_BOAR, 'Boar Corpse', **_HELPER)
creature_model(NPC_CORPSE_BOAR, display_id=DISPLAY_CORPSE_BOAR)

glutton_bile_stalker_301987 = creature_template(NPC_GLUTTON_BILE_STALKER, 'Bile', **_HELPER)
creature_model(NPC_GLUTTON_BILE_STALKER, display_id=DISPLAY_INVISIBLE_STALKER)

# --- Disease Cloud ----------------------------------------------------------------------------------------------------

disease_cloud_look_221820 = _worn_look(
    SPELL_DISEASE_CLOUD_LOOK, 'Disease Cloud', GL_CLOUD,
    f'{_D4}: the fog on him from his reset to his death (the stock Disease Cloud 12627 is gone with his SmartAI). V '
    'GL_CLOUD (SV 90558, the shipped green fog at 6 yd; stock SV 1712 is only 3.7 yd). Look only: the script hits '
    '(221821).', icon=_ICON_CLOUD,
)

disease_cloud_hit_221821 = _script_hit(
    SPELL_DISEASE_CLOUD_HIT, 'Disease Cloud', School.NATURE, 'Choking on the stench of rot.',
    f'{_D4}: every 3 s, 1% of the reference row to every fight player within 5 yd of him, the tank row on the tank. '
    'Unavoidable while in melee, no Weakened (a healer check). Exact amount from the script.', icon=_ICON_CLOUD,
)

# --- Feeding, the bite, Fattened --------------------------------------------------------------------------------------

meal_look_221822 = _worn_look(
    SPELL_MEAL_LOOK, 'Feeding', GL_MEAL,
    f'{_D4}: on him for the 4 s meal at a corpse (the meal emote names it, lines 4-8); the script takes it off when '
    'he goes back to his target. V GL_MEAL (SV 5724, Cannibalize\'s glow; the model has no eat animation).',
    icon=_ICON_MEAL,
)

on_the_menu_221823 = _mark(
    SPELL_ON_THE_MENU, 'On the Menu', ON_THE_MENU_MS, 'The Glutton wants a bite.',
    'The Glutton is coming for a bite.',
    f'{_D4}: no corpse left at the hungry emote: the nearest player gets this mark with the emote (line 9) and is '
    'bitten 3 s later (221824). The boss descriptor\'s pre-heal entry names this aura (P8): the bots heal its carrier '
    'to 95% first. The bite takes it off; it outlasts the warning only as a margin.', icon=_ICON_BITE,
)

bite_221824 = _script_hit(
    SPELL_BITE, 'Bite', School.NORMAL, 'Bitten by the Glutton.',
    f'{_D4}: the bite with no corpse left: 40% (heroic 80%, ruling 20: the soft enrage) of the reference row, the '
    'tank row on the tank, times 1 + 10% a Fattened stack; he heals 5% of his health and yells (line 10). No dodge: '
    'the healers pre-heal. Exact amount from the script.', icon=_ICON_BITE,
)

fattened_221825 = _stacking_buff(
    SPELL_FATTENED, 'Fattened', AuraType.MOD_DAMAGE_PERCENT_DONE, FATTENED_PCT, SCHOOL_MASK_ALL,
    'Damage done increased.', 'Fattened on the living. Hits harder.',
    f'{_D4}: heroic, each bite adds a stack for the fight: +10% damage done a stack (his melee; the script adds the '
    'same to the bite), no cap (ruling 20); his size grows with it to a visual cap of 1.3. Removed on his reset, '
    'evade or death.', icon=_ICON_MEAL,
)

# --- Bile -------------------------------------------------------------------------------------------------------------

bile_look_221826 = _aimed_look(
    SPELL_BILE_LOOK, 'Bile', ID_BILE,
    f'{_D4}: the vomit from him to Bile\'s carrier as the carried circle lands. V ID_BILE (SV 2619, Bile Vomit '
    '27807\'s acid stream). Look only.', icon=_ICON_BILE,
)

bile_hit_221827 = resolve_copy(
    SPELL_BILE_HIT, 'Bile', School.NATURE, 'Splashed with bile.',
    f'{_D4}: every 15 s from 10 s (heroic 12 s) a random player, the tank included, carries a 4 yd circle for 2 s '
    '(tag 1122); at the landing everyone else inside takes 30% (heroic 50%) of the reference row, the tank row on '
    'the tank, and Weakened. The carrier is spared (s7 #11 A): the pool left behind is the cost. Copy of the resolve '
    'spell (Nature).', icon=_ICON_BILE,
)

bile_pool_hit_221828 = resolve_copy(
    SPELL_BILE_POOL_HIT, 'Bile Pool', School.NATURE, 'Standing in bile.',
    f'{_D4}: the 4 yd pool Bile leaves where it lands, for the fight (tag 1124): 2% of the reference row a second to '
    'anyone in it, the tank row on the tank. No Weakened (lingering). A corpse within its reach dissolves at the '
    'landing. Copy of the resolve spell (Nature).', icon=_ICON_BILE,
)

bile_pool_look_221829 = _worn_look(
    SPELL_BILE_POOL_LOOK, 'Bile Pool', ID_BILE_POOL_STATE,
    f'{_D4}: the goo on a pool\'s stalker (301987) until the pull ends. V ID_BILE_POOL_STATE (SV 90343, the shipped '
    'Deadmines goo, 4 yd; Slime Pool\'s SV 118 is a one-shot cloud and never wired).', icon=_ICON_BILE,
)

bile_mark_221838 = _mark(
    SPELL_BILE_MARK, 'Bile', BILE_MARK_MS, 'Marked for the Glutton\'s bile.', 'Carrying the bile. Drop it away.',
    f'{_D4}: on Bile\'s carrier for the 2 s carry, with the emote (line 11); the landing takes it off. Harmless '
    '(DUMMY): the registry\'s circle is the mechanic.', icon=_ICON_BILE,
)

# --- the eaten abilities ----------------------------------------------------------------------------------------------

gore_hit_221830 = resolve_copy(
    SPELL_GORE_HIT, 'Gore', School.NORMAL, 'Gored by the Glutton.',
    f'{_D4}: eaten from a Quilguard: a 4 yd lane from him at the farthest player, 5 yd past them, 2 s warning while '
    'he stands, then he runs it (tag 1125): 30% (heroic 50%) of the reference row, the tank row on the tank, and '
    'Weakened. A second helping (heroic) runs a second lane from where the first ends. Copy of the resolve spell '
    '(Physical).', icon=_ICON_GORE,
)

gore_look_221831 = self_visual(
    SPELL_GORE_LOOK, 'Gore', TK_CHARGE,
    f'{_D4}: on him as he runs the Gore lane. V TK_CHARGE (SV 867, a charge; Gore 4102\'s SV 39 needs an animation '
    'his model lacks). Visual only.', icon=_ICON_GORE,
)

frost_breath_221832 = cast_bar(
    SPELL_FROST_BREATH, 'Frost Breath', BREATH_CAST_MS, 'Draws a freezing breath.',
    f'{_D4}: eaten from a Frostweaver: the 2 s bar while a 15 yd frontal (60 degrees; a second helping 90) is drawn '
    'in front of him. Frost and must land (InterruptFlags 0, PreventionType 0; no kick, s3.5). No effect of its own: '
    'the registry\'s frontal (221833, tag 1126) owns the hit. V GL_BREATH (SV 632, Frost Breath 3129).',
    icon=_ICON_BREATH, visual=GL_BREATH, school=School.FROST,
)

frost_breath_hit_221833 = resolve_copy(
    SPELL_FROST_BREATH_HIT, 'Frost Breath', School.FROST, 'Caught in the frost breath.',
    f'{_D4}: the 15 yd frontal at the bar\'s end: 30% (heroic 50%) of the reference row to anyone in it but his '
    'target, and Weakened (tag 1126). Copy of the resolve spell (Frost).', icon=_ICON_BREATH,
)

venom_spit_look_221834 = _aimed_look(
    SPELL_VENOM_SPIT_LOOK, 'Venom Spit', GL_SPIT,
    f'{_D4}: the spit from him at each Venom Spit player as the circles are drawn. V GL_SPIT (SV 809, Venom Spit '
    '6917\'s goo bolt). Look only.', icon=_ICON_SPIT,
)

venom_spit_hit_221835 = resolve_copy(
    SPELL_VENOM_SPIT_HIT, 'Venom Spit', School.NATURE, 'Splashed with venom.',
    f'{_D4}: eaten from a Tomb Fiend: 5 yd circles under two random players, the tank included, 2 s warning (tag '
    '1127): 30% (heroic 50%) of the reference row, the tank row on the tank, and Weakened. A second helping (heroic) '
    'throws a second volley of two as the first lands. Copy of the resolve spell (Nature).', icon=_ICON_SPIT,
)

ravenous_221836 = _stacking_buff(
    SPELL_RAVENOUS, 'Ravenous', AuraType.MOD_MELEE_HASTE, RAVENOUS_PCT, 0,
    'Attack speed increased.', 'Ravenous. Attacks faster.',
    f'{_D4}: eaten from a Ghoul: +30% attack speed a stack for the fight (the stock Frenzy 12795 at 20% is gone). '
    'Heroic\'s second Ghoul stacks it. V GL_RAVENOUS (SV 870, a red tint).', icon=_ICON_RAVENOUS, visual=GL_RAVENOUS,
)

thick_hide_221837 = _stacking_buff(
    SPELL_THICK_HIDE, 'Thick Hide', AuraType.MOD_DAMAGE_PERCENT_TAKEN, -THICK_HIDE_PCT, SCHOOL_MASK_ALL,
    'Damage taken reduced.', 'Thick hide. Takes less damage.',
    f'{_D4}: eaten from a Boar: 15% less damage taken a stack for the fight. Heroic\'s second Boar stacks it (30%). '
    'V GL_THICK_HIDE (SV 90956, the shipped gray tint).', icon=_ICON_THICK_HIDE, visual=GL_THICK_HIDE,
)
