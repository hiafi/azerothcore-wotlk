"""
Razorfen Kraul build D7, the Blind Hunter (4425), the 30% rare, "Screech", normal and heroic (.agents/plans/razorfen-
kraul-build/razorfen-kraul-build.HANDOFF.md s3.5 D7 digest, s3.6, s3.9 row 8, s7 #8, #17, #22, #33, #34; build spec
docs/dungeons/razorfen-kraul-rework.md "Blind Hunter (rare)", S:919-972). WP-D7 owns this file: its spells sit in
kSpellsBlindHunter 220710-220729 (modules/mod-dungeon-bosses src/RazorfenKraul/RazorfenKraulRework.h);
BlindHunterLogic.h names the same ids at the same offsets. It has no creature of its own.

- 4425 the Blind Hunter: WP-S0's binding below (boss_binding: the boss script, SmartAI off (the S0 rev drops the stock
  rows: the despawn at AI init and Shock), the s3.6 normal HealthModifier 42.50 = 34,000 on the level 27 warrior base
  800 (spec 17,000 x2.0), immunity 1977 (stun, fear and horror immune: s7 #8, he had none), INSTANCE_BIND with both
  assist flags, detection 12). The stock DamageModifier 1.7 and the faction 16 stay. One creature_template_columns
  call per entry (never declare it twice). His 30% roll is the instance's (s7 #17 A, saved once per instance), not
  this file's. His text is hand SQL (rev_blind_hunter_razorfen_kraul.sql: one boss emote).

Spells. Every number a hit carries is a percent of the reference row (the tank row on the tank) the script sets per
target (CastCustomSpell base point 0, DungeonKit::RefFlatOn); nothing here carries a damage number. Weakened is the
registry's own stack (rule 22), added by the script.

  220710  Screech             the 2 s bar, Shadow, not kickable (InterruptFlags 0: it must land; he has no kickable
                              cast), the screech ring and silence breath (V BH_SCREECH, SV 875)
  220711  Dive                the dive on a mover: Blood Swoop's trail and impact (V BH_DIVE, SV 11183), on him
  220712  Dive                the dive's hit, 40% (heroic 70%) of the reference row to each mover (Shadow)
  220713  Lost                4 s on him when nobody failed a Screech: 25% more damage taken (all schools)
  220714  Sharpened Senses    heroic: a stack for each dive that lands, for good, no cap: 20% melee haste a stack
  220715  Shock               the filler: a random player within 30 yd (the stock 12553's look and school), 7% (heroic
                              25%)
  220716-220729 spare.

Visual ids are WP-V's (._visuals; every look is unconfirmed until seen in game). HoldStill has no marker (s7 #34 A):
the bar, the emote and the screech ring are the cue.
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import (
    ATTR1_NO_THREAT,
    RESOLVE_RAW,
    TARGET_UNIT_TARGET_ENEMY,
)
from lib.dsl.registry import creature_template_columns, spell

from ._common import (
    ATTR0_NO_IMMUNITIES,
    ATTR4_NO_CAST_LOG,
    TARGET_UNIT_CASTER,
    aura_text,
    boss_binding,
    cast_bar,
    kit_raw,
    self_visual,
)
from ._visuals import BH_DIVE, BH_HASTE, BH_LOST, BH_SCREECH, BH_SHOCK

BLIND_HUNTER = 4425

blind_hunter_4425 = creature_template_columns(BLIND_HUNTER, **boss_binding(BLIND_HUNTER))

_D7 = 'Razorfen Kraul build WP-D7 (the Blind Hunter)'

# The spell ids (BlindHunterLogic.h HunterSpells: kSpellsBlindHunter.first + n).
SCREECH = 220710
DIVE_LOOK = 220711
DIVE_HIT = 220712
LOST = 220713
SENSES = 220714
SHOCK = 220715

# BlindHunterLogic.h Tune: kScreechBarMs (the bar), kLostMs (the aura), kLostTakenPct, kHastePctPerStack,
# kHasteStackCeiling (the client's counter).
SCREECH_CAST_MS = 2000
LOST_MS = 4000
LOST_TAKEN_PCT = 25
HASTE_PCT_PER_STACK = 20
HASTE_STACK_CEILING = 255

_SCHOOL_MASK_ALL = 127
_SCRIPT_EXACT = f'{_D7}: an exact amount from the script (CastCustomSpell base point 0, RefFlatOn)'
_FIXED_PCT = f'{_D7}: a flat percent modifier, not a damage value'

# Icons of the stock spells each one stands in for (stock Spell.dbc SpellIconID, read 2026-12-10).
_ICON_SCREECH = 150             # Piercing Screech 16576
_ICON_SHOCK = 117               # Shock 12553
_ICON_DIVE = 146                # Blood Swoop 50922
_ICON_LOST = 538                # Hunter's Mark 1130
_ICON_FRENZY = 95               # Frenzy 8269


def _script_hit(spell_id: int, name: str, school: School, desc: str, notes: str, icon: int, visual: int):
    """A hit whose amount the script sets (CastCustomSpell base point 0, DieSides 0: exact; RefFlatOn of the reference
    row, the tank row on the tank) with the resolve attribute set (the Alexei Rod and Hydrospawn pattern): no active
    defense, no redirection or reflection, no threat, cannot crit, ignores caster modifiers."""
    return spell(
        id=spell_id, name=name, school=school, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
        mana_cost_pct=0, range_yards=100.0, duration_ms=0,
        effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_points=0, die_sides=0,
                        implicit_target_a=TARGET_UNIT_TARGET_ENEMY, potency_excluded=_SCRIPT_EXACT)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(desc, SpellVisualID_1=visual, **RESOLVE_RAW),
    )


# --- BH1 Screech ------------------------------------------------------------------------------------------------------

screech_220710 = cast_bar(
    SCREECH, 'Screech', SCREECH_CAST_MS, 'Screeches and listens.',
    f'{_D7}, BH1: his 2 s bar every 12 s from 8 s (heroic every 8 to 14 s), with the emote "%s screeches and '
    'listens...". Shadow and not interruptible (InterruptFlags 0, PreventionType 0: it must land, and he has no '
    'kickable cast to share a school with, rule 26). Melee haste never shortens it (it is a spell cast). The registry '
    'HoldStill (tag 820) opens the moment it ends: 2 s in which a mover (heroic: a mover, an attacker or a caster) '
    'is dived on. The screech ring and the silence breath are V BH_SCREECH (SV 875, Piercing Screech 16576\'s look; '
    'fallback SV 798).',
    icon=_ICON_SCREECH, visual=BH_SCREECH, school=School.SHADOW,
)

dive_look_220711 = self_visual(
    DIVE_LOOK, 'Dive', BH_DIVE,
    f'{_D7}, BH1: the dive on him as he runs at a mover (V BH_DIVE, SV 11183, Blood Swoop\'s trail and impact; '
    'fallbacks SV 867, SV 1104). Triggered, visual only.',
    icon=_ICON_DIVE, school=School.SHADOW,
)

dive_hit_220712 = _script_hit(
    DIVE_HIT, 'Dive', School.SHADOW, 'Struck by a diving bat.',
    f'{_D7}, BH1: each mover\'s hit, the tank included (its own row): 40% (heroic 70%) of the reference row plus one '
    'Weakened (the script adds it), once per player a Screech. It lands when his dive reaches the player, or at the '
    'window\'s close for a mover he could not reach. Shadow and not Physical (armor must not change a percent). Exact '
    'amount from the script (DungeonKit::RefFlatOn).',
    _ICON_DIVE, BH_DIVE,
)

# --- BH2 Lost ---------------------------------------------------------------------------------------------------------

lost_220713 = spell(
    id=LOST, name='Lost', school=School.NORMAL, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=LOST_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_TAKEN,
                    base_points=LOST_TAKEN_PCT - 1, die_sides=1, misc_value=_SCHOOL_MASK_ALL,
                    implicit_target_a=TARGET_UNIT_CASTER, potency_excluded=_FIXED_PCT)],
    spell_icon_id=_ICON_LOST,
    notes=f'{_D7}, BH2: a Screech nobody failed, 4 s: he circles blindly (a ring on floor, the room\'s walls and the '
          'floor tested, no melee) and takes 25% more damage from every school. His own aura: not dispellable, '
          'not purgeable. The Hunter\'s Mark head State (V BH_LOST, SV 3239; fallback the shipped cursed head).',
    raw_overrides=kit_raw(aura_text('Cannot find anyone. Takes more damage.'),
                          aura_text('Cannot find anyone. Takes more damage.'), instant=True,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG, SpellVisualID_1=BH_LOST),
)

# --- BH3 Sharpened Senses (heroic) ------------------------------------------------------------------------------------

senses_220714 = spell(
    id=SENSES, name='Sharpened Senses', school=School.NORMAL, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_MELEE_HASTE,
                    base_points=HASTE_PCT_PER_STACK - 1, die_sides=1, implicit_target_a=TARGET_UNIT_CASTER,
                    potency_excluded=_FIXED_PCT)],
    spell_icon_id=_ICON_FRENZY,
    notes=f'{_D7}, BH3 (heroic): a stack for each dive that lands, for good, no cap by design: 20% more melee attack '
          'speed a stack (the engine multiplies the amount by the stacks; CumulativeAura 255 is the client\'s counter '
          'and the technical ceiling, logged when reached). Melee only: spell casts (the Screech bar, whose length '
          'the HoldStill window is timed to) are never hasted. Not dispellable, not purgeable; removed at a reset. '
          'The frenzy red tint (V BH_HASTE, SV 870).',
    raw_overrides=kit_raw(aura_text('Attacks faster.'), aura_text('Attacks faster.'), instant=True,
                          CumulativeAura=HASTE_STACK_CEILING, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx4=ATTR4_NO_CAST_LOG, SpellVisualID_1=BH_HASTE),
)

# --- BH4 Shock --------------------------------------------------------------------------------------------------------

shock_220715 = _script_hit(
    SHOCK, 'Shock', School.NATURE, 'A jolt from the bat.',
    f'{_D7}, BH4: the stock Shock 12553\'s copy (rule 84: a kept stock spell is a copy in the slice) on a random '
    'player within 30 yd, the tank included, every 6 to 9 s: 7% of the reference row (the stock 109 to 117 is 6.9% of '
    'a level 27 non-tank row of 1,644), heroic 25% (s7 #33, a placeholder tuned after the clears). Instant, Nature, '
    'unavoidable and not kickable. The stock look (V BH_SHOCK, SV 97). Exact amount from the script.',
    _ICON_SHOCK, BH_SHOCK,
)
