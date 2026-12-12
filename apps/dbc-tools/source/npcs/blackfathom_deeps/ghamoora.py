"""
Blackfathom Deeps build D2, Ghamoo-ra (4887), the giant turtle on his island, normal and heroic
(.agents/plans/blackfathom-deeps-build/blackfathom-deeps-build.HANDOFF.md s3.5 D2, s3.6, s3.9 rows 2 and 3, s7 #22 A,
#24 A; build spec docs/dungeons/blackfathom-deeps-rework.md "Ghamoo-ra"). WP-D2 owns this file: its spells sit in
221060-221119, its creatures in 301926-301929 (modules/mod-dungeon-bosses
src/BlackfathomDeeps/BlackfathomDeepsRework.h); GhamooraLogic.h names the same ids at the same offsets
(lib/test_blackfathom_deeps_ghamoora.py pins both sides).

- 4887 Ghamoo-ra: WP-S0's binding below (boss_binding: the boss script, SmartAI off (the S0 rev drops the stock rows),
  the s3.6 normal HealthModifier, immunity 1977, INSTANCE_BIND with both assist flags, detection 12): warrior 23 base
  605 x 66.12 = 40,003; the stock DamageModifier 1.7 and faction 128 stay. D2 adds BaseAttackTime 2400 (S: Bite, a
  2.4 s swing) to the same call, and his model at scale 3 (S: scale 3; V GHAMOORA_SCALE) on the stock row 5027.
- 301926 Spout: the jet's stalker (the kit line light's anchor; KIT_HELPER, invisible).
- 301927 Water Orb: a dropped orb (V DISPLAY_WATER_ORB 20782 at WATER_ORB_SCALE 1.5, a 3 yd ball) wearing the patch.
- 301928 Geyser: a geyser's stalker (invisible), wearing the eruption when the geyser resolves.
- 301929 spare. No heroic templates for the helpers (unselectable scenery).

Spells. Every number a hit carries is a percent of the reference row (the tank row on the tank): the registry's
resolve copies set it per target, the script hits by CastCustomSpell (base point 0, DungeonKit::RefFlatOn). Nothing
here carries a damage number. The kick table (s3.5): none. The wind-up is a must-land bar (InterruptFlags 0,
PreventionType 0).

  221060  Spout              the 3 s wind-up bar at the center (Frost, must land)
  221061  Spout              the jet on him while it turns (V GH_SPOUT, SV 94116, his breath)
  221062  Spout              the jet's hit: resolve copy (Frost)
  221063  Drenched           a jet hit's stacking debuff, 60 s (the script reads the stacks)
  221064  Shell Spin         the shell on him while the jet turns (V GH_SHELL, SV 94118)
  221065  Shell Spin         the 5 yd persistent circle's ticks: resolve copy (Physical)
  221066  Spray              everyone every 2 s while the jet turns (script hit, Frost)
  221067  Water Orb          the 4 s bubble on the carrier (V GH_BUBBLE_HEAD, SV 8399)
  221068  Water Orb Splash   an orb dropped: everyone (script hit, Frost)
  221069  Burst              an orb touched: resolve copy (Frost)
  221070  Geyser             a heroic geyser: resolve copy (Frost)
  221071  Geyser             the eruption on its stalker (V GH_GEYSER, SV 94117)
  221072  Water Orb          the 3 yd patch on the orb (V GH_PATCH, SV 94115)
  221073-221119 spare.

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
)
from ._visuals import (
    DISPLAY_GHAMOORA,
    DISPLAY_INVISIBLE_STALKER,
    DISPLAY_WATER_ORB,
    GH_BUBBLE_HEAD,
    GH_GEYSER,
    GH_PATCH,
    GH_SHELL,
    GH_SPOUT,
    GHAMOORA_SCALE,
    WATER_ORB_SCALE,
)

GHAMOORA = 4887
BITE_SWING_MS = 2400                # S: Bite, a 2.4 s swing

ghamoora_4887 = creature_template_columns(GHAMOORA, **boss_binding(GHAMOORA, BaseAttackTime=BITE_SWING_MS))

# S: scale 3. The stock model row (display 5027, VerifiedBuild 12340, SELECT 2026-12-11) at the spec's scale.
creature_model(GHAMOORA, display_id=DISPLAY_GHAMOORA, scale=GHAMOORA_SCALE, verified_build=12340)

_D2 = 'Blackfathom Deeps build WP-D2 (Ghamoo-ra)'

# --- ids (GhamooraLogic.h GhamooraSpells: kSpellSlice.first + n) ----------------------------------------------------

SPELL_SPOUT_WINDUP = 221060
SPELL_SPOUT_LOOK = 221061
SPELL_SPOUT_HIT = 221062
SPELL_DRENCHED = 221063
SPELL_SHELL_LOOK = 221064
SPELL_SHELL_SPIN_HIT = 221065
SPELL_SPRAY = 221066
SPELL_ORB_BUBBLE = 221067
SPELL_ORB_SPLASH = 221068
SPELL_ORB_BURST_HIT = 221069
SPELL_GEYSER_HIT = 221070
SPELL_GEYSER_LOOK = 221071
SPELL_ORB_PATCH_LOOK = 221072
SPELLS_USED = 13

NPC_JET_STALKER = 301926
NPC_WATER_ORB = 301927
NPC_GEYSER_STALKER = 301928
HELPER_LEVEL = 23

# --- numbers (GhamooraLogic.h Tune; the DT test pins them) ------------------------------------------------------------

WINDUP_CAST_MS = 3000
DRENCHED_MS = 60000
ORB_BUBBLE_MS = 4000
DRENCHED_MAX_STACKS = 255           # the spell's cap; normal holds one (the script's AddStacks max)

_SCRIPT_EXACT = f'{_D2}: an exact amount from the script (CastCustomSpell base point 0, RefFlatOn)'

# Icons of the stock spells each one stands in for (stock Spell.dbc SpellIconID, read 2026-12-11).
_ICON_SPOUT = 187                   # Spout 37431 (The Lurker Below)
_ICON_GEYSER = 94                   # Geyser 37427
_ICON_BUBBLE = 2255                 # Water Bubble Head 35923, Water Bubble 35929
_ICON_SHELL = 1588                  # Shell Shield 26064
_ICON_WATERBOLT = 176               # Waterbolt 31707 (Spray, the splash)

# --- texts (rule 99: boss emotes type 41; hand SQL in rev_ghamoora_blackfathom_deeps.sql, rendered by
# _common.creature_text_sql(GHAMOORA, TEXTS, TEXT_COMMENT); GhamooraLogic.h GhamooraTexts names the groups) ----------

TEXT_COMMENT = 'Ghamoo-ra (Blackfathom Deeps build D2)'
TEXTS = [
    boss_emote(0, '%s pulls into his shell and begins to turn!'),
    boss_emote(1, '%s spits a water orb at $n!'),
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


def _worn_look(spell_id: int, name: str, visual: int, notes: str, *, icon: int, school: School = School.FROST):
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


# --- the helpers ------------------------------------------------------------------------------------------------------

_HELPER = {**KIT_HELPER, 'minlevel': HELPER_LEVEL, 'maxlevel': HELPER_LEVEL, 'rank': 0, 'unit_class': 1,
           'type': TYPE_NOT_SPECIFIED}

ghamoora_jet_301926 = creature_template(NPC_JET_STALKER, 'Spout', **_HELPER)
creature_model(NPC_JET_STALKER, display_id=DISPLAY_INVISIBLE_STALKER)

ghamoora_orb_301927 = creature_template(NPC_WATER_ORB, 'Water Orb', **_HELPER)
creature_model(NPC_WATER_ORB, display_id=DISPLAY_WATER_ORB, scale=WATER_ORB_SCALE)

ghamoora_geyser_301928 = creature_template(NPC_GEYSER_STALKER, 'Geyser', **_HELPER)
creature_model(NPC_GEYSER_STALKER, display_id=DISPLAY_INVISIBLE_STALKER)

# --- GH1 Spout, Drenched ----------------------------------------------------------------------------------------------

spout_windup_221060 = cast_bar(
    SPELL_SPOUT_WINDUP, 'Spout', WINDUP_CAST_MS, 'Pulls into the shell and readies a jet of water.',
    f'{_D2}, GH1: first at 15 s, then every 40 s, he crawls to the island\'s center, emotes (line 0) and casts this '
    '3 s bar while the jet shows dark beside him (the warning). Frost and must land (InterruptFlags 0, '
    'PreventionType 0; no kick, s3.5). No effect of its own: the kit line light (tag 920) owns the jet.',
    icon=_ICON_SPOUT, school=School.FROST,
)

spout_look_221061 = _worn_look(
    SPELL_SPOUT_LOOK, 'Spout', GH_SPOUT,
    f'{_D2}, GH1: the jet on him while it turns (16 s); his breath attachment wears it, so he faces the jet\'s bearing '
    '(the script turns him with it). V GH_SPOUT (SV 94116, the Lurker\'s Spout breath at 1.6, about 35 yd; no stock '
    'alternate: SV 8669 at stock size is wrong).', icon=_ICON_SPOUT,
)

spout_hit_221062 = resolve_copy(
    SPELL_SPOUT_HIT, 'Spout', School.FROST, 'Struck by a jet of water.',
    f'{_D2}, GH1: a player the 45 by 4 yd jet catches (once a Spout): 45% (heroic 70%) of the reference row, the tank '
    'row on the tank, plus 50% a Drenched stack, and Weakened (the registry, tag 920); then thrown 15 yd out, behind '
    'the jet, onto the island. Copy of the resolve spell (Frost).', icon=_ICON_SPOUT,
)

drenched_221063 = spell(
    id=SPELL_DRENCHED, name='Drenched', school=School.FROST, dispel=0, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=DRENCHED_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_SPOUT,
    notes=f'{_D2}, GH2: each jet hit adds a stack (60 s, refreshed): the next Spout hit deals 50% more a stack. Normal '
          'holds one stack (the script\'s AddStacks max), heroic has no cap (CumulativeAura 255). No effect of its '
          'own (the script reads the stacks); not dispellable (Dispel 0; s3.5: no dispel), removed at a reset.',
    raw_overrides=kit_raw(aura_text('Soaked through by the jet.'),
                          aura_text('Soaked through. The next jet hits harder.'), CastingTimeIndex=1,
                          CumulativeAura=DRENCHED_MAX_STACKS),
)

# --- GH3 Shell Spin, Spray --------------------------------------------------------------------------------------------

shell_look_221064 = _worn_look(
    SPELL_SHELL_LOOK, 'Shell Spin', GH_SHELL,
    f'{_D2}, GH3: the shell on him from the wind-up to the jet\'s end. V GH_SHELL (SV 94118, the shell shield at 2.7; '
    'fallback SV 94050).', icon=_ICON_SHELL, school=School.NORMAL,
)

shell_spin_hit_221065 = resolve_copy(
    SPELL_SHELL_SPIN_HIT, 'Shell Spin', School.NORMAL, 'Caught by the spinning shell.',
    f'{_D2}, GH3: while the jet turns, a 5 yd persistent circle on him (tag 922): 10% (heroic 25%) of the reference '
    'row a second, the tank row on the tank. No Weakened (lingering). Copy of the resolve spell (Physical).',
    icon=_ICON_SHELL,
)

spray_221066 = _script_hit(
    SPELL_SPRAY, 'Spray', School.FROST, 'Drenched by the spray of the jet.',
    f'{_D2}, GH4: while the jet turns, every 2 s: 3% (heroic 5%) of the reference row to everyone in the fight, the '
    'tank row on the tank. Unavoidable, no Weakened (a healer check). Exact amount from the script.',
    icon=_ICON_WATERBOLT,
)

# --- GH5 Water Orb ----------------------------------------------------------------------------------------------------

orb_bubble_221067 = spell(
    id=SPELL_ORB_BUBBLE, name='Water Orb', school=School.FROST, dispel=0, mechanic=0,
    attributes=ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=100.0, duration_ms=ORB_BUBBLE_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_BUBBLE,
    notes=f'{_D2}, GH5: every 6 s from 4 s (normal: between Spouts only) a random player, the tank included, carries '
          'the orb for 4 s (a 3 yd circle follows them, tag 924; heroic while the jet turns 929) and the emote names '
          'them (line 1); it drops where they stand. Harmless on its own (DUMMY). V GH_BUBBLE_HEAD (SV 8399, Water '
          'Bubble Head 35923\'s look).',
    raw_overrides=kit_raw(aura_text('Carrying a water orb.'), aura_text('Carrying a water orb. Drop it far out.'),
                          CastingTimeIndex=1, SpellVisualID_1=GH_BUBBLE_HEAD, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)

orb_splash_221068 = _script_hit(
    SPELL_ORB_SPLASH, 'Water Orb Splash', School.FROST, 'A water orb splashes down.',
    f'{_D2}, GH5: each orb dropped splashes everyone in the fight for 5% (heroic 8%) of the reference row, the tank '
    'row on the tank. Unavoidable, no Weakened. Exact amount from the script.', icon=_ICON_WATERBOLT,
)

orb_burst_hit_221069 = resolve_copy(
    SPELL_ORB_BURST_HIT, 'Burst', School.FROST, 'Burst a water orb.',
    f'{_D2}, GH5: a player touching a dropped orb bursts it (tags 925, heroic in the jet 930): 20% (heroic 40%) of the '
    'reference row, the tank row on the tank, Weakened (the registry) and a short knockback (the script). Normal: '
    'the jet bursts every orb it sweeps, harmlessly. Copy of the resolve spell (Frost).', icon=_ICON_BUBBLE,
)

orb_patch_look_221072 = _worn_look(
    SPELL_ORB_PATCH_LOOK, 'Water Orb', GH_PATCH,
    f'{_D2}, GH5: the 3 yd patch on a dropped orb (301927) until it bursts. V GH_PATCH (SV 94115, the water bubble at '
    '0.8; fallback SV 8403).', icon=_ICON_BUBBLE,
)

# --- GH6 Geysers (heroic) ---------------------------------------------------------------------------------------------

geyser_hit_221070 = resolve_copy(
    SPELL_GEYSER_HIT, 'Geyser', School.FROST, 'Thrown up by a geyser.',
    f'{_D2}, GH6 (heroic): while the jet turns, a batch every 0.5 s of 4 yd circles at random spots within 25 yd '
    '(2, then one more each Spout), 2 s markers (tag 923): 40% of the reference row, the tank row on the tank, '
    'Weakened (the registry) and a 1.5 s knock up (the script). Copy of the resolve spell (Frost).', icon=_ICON_GEYSER,
)

geyser_look_221071 = self_visual(
    SPELL_GEYSER_LOOK, 'Geyser', GH_GEYSER,
    f'{_D2}, GH6: the eruption on the geyser\'s stalker (301928) as it resolves. V GH_GEYSER (SV 94117, the geyser '
    'impact at 0.7, about a 4 yd radius; fallback SV 94002). Visual only.', icon=_ICON_GEYSER, school=School.FROST,
)
