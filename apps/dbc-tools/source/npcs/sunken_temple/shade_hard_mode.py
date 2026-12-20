"""
Sunken Temple build D6H, Wake the Dreamer: the Shade of Eranikus's hard mode (heroic only, human only)
(.agents/plans/sunken-temple-build/sunken-temple-build.HANDOFF.md s3.5 D6H, s3.6; build spec
docs/dungeons/sunken-temple-rework.md S:1419-1465). WP-D6H owns this file: its spells sit in kSpellsShadeHardMode
224160-224239, its creatures in 302175-302189 and its GO 301629 (the font's fallback twin, unused: the font carries the
option beside its quest list) (modules/mod-dungeon-bosses src/SunkenTemple/SunkenTempleRework.h; WakeTheDreamerLogic.h
names the same ids; lib/test_sunk_shade_hard_mode.py pins both lists; the texts are the core SQL rev
rev_shade_hard_mode_sunken_temple.sql).

The trigger: the Essence Font 148512 (GO spawn 14724; ScriptName go_essence_font_wake, bound by the S0 rev; its gossip
sends SetGuidData(DATA_SHADE_HM_TOGGLE 110, player)); the instance keeps the flag (DATA_SHADE_HM_ARMED 102, saved),
decides the pull and writes the kill slot 15. The engine side is the package (shade_of_eranikus_hard_mode.cpp on D6's
ShadeFight.h hooks) and the instance.

The brood: new entries on the looks of his stock children (the spec's table), level 50 elite of his faction, no XP, no
loot. The script sets their exact health (WakeTheDreamerLogic.h Tune); the HealthModifier is the warrior 50 base 2,215
times the same. No heroic template until WP-H lists them in `extra=` (they come on the heroic map only).

- 302175 Nightmare Wyrmkin: 15,000 (x 6.773). Lull, the one kick of the brood (immunity 1981: INTERRUPT and SILENCE
  open, the kick table's HM Wyrmkin row). Nightmare Wyrmkin 5280's look (CDI 7863) and DamageModifier 3.25.
- 302176 Nightmare Wanderer: 15,000 (x 6.773). Walks to the nearest cloud and drinks it. Nightmare Wanderer 5283's look
  (CDI 181) and DamageModifier 3.
- 302177 Nightmare Scalebane: 30,000 (x 13.545). Cleave, a Frontal on its tank, and the armor cut. Nightmare Scalebane
  5277's look (CDI 7903) and DamageModifier 3.

Spells. The Cleave's hit is the registry's resolve copy; Lull lands through D6's PutToSleep (D6's Deep Slumber and
Restless); the armor cut is the Scalebane's AddStacks.

  224160  Lull               the Wyrmkin's 2.5 s kickable bar (InterruptFlags 0x08, PreventionType 1; SV 7982)
  224161  Drink the Dream    the Wanderer's look as it drinks a cloud (SV 830)
  224162  Cleave             50% in the Scalebane's 90 degree 8 yd Frontal, Weakened (resolve copy, Physical)
  224163  Cleave             the Scalebane's swing at the resolve (Cleave SV 219)
  224164  Sundered           its tank's armor -8% a stack, 5 stacks at most, 15 s
  224165-224239 spare.
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import ATTR1_NO_THREAT, ATTR2_IGNORE_LINE_OF_SIGHT
from lib.dsl.registry import creature_model, creature_template, spell

from ._common import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR4_NO_CAST_LOG,
    FLAGS_EXTRA_DONT_CALL_ASSISTANCE,
    FLAGS_EXTRA_IGNORE_ALL_ASSISTANCE_CALLS,
    FLAGS_EXTRA_NO_XP,
    IMMUNITY_KICKABLE,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    TYPE_DRAGONKIN,
    aura_text,
    heroic_entry,
    kit_creature,
    kit_raw,
    resolve_copy,
    self_visual,
    yell,
)
from ._visuals import (
    SH_HM_CLEAVE,
    SH_HM_DRINK,
    SH_HM_LULL,
    SH_HM_SCALEBANE_CDI,
    SH_HM_WANDERER_CDI,
    SH_HM_WYRMKIN_CDI,
)

NIGHTMARE_WYRMKIN = 302175
NIGHTMARE_WANDERER = 302176
NIGHTMARE_SCALEBANE = 302177

_D6H = 'Sunken Temple build WP-D6H (Wake the Dreamer, the Shade\'s hard mode)'

# --- constants (WakeTheDreamerLogic.h Tune; lib/test_sunk_shade_hard_mode.py pins each against the header) ----------

LEVEL = 50
FACTION_SHADE = 50                  # 5709's stock faction (his children's too)
LULL_CAST_MS = 2500                 # kLullCastMs
SUNDER_MS = 15000                   # kSunderMs
SUNDER_ARMOR_PCT = 8                # kSunderArmorPct
SUNDER_MAX_STACKS = 5               # kSunderMaxStacks
CAST_RANGE = 100.0

# creature_classlevelstats basehp0, warrior level 50 (SunkenTempleRework.h kBaseHealthWarrior50): 2,215.
WYRMKIN_HEALTH_MODIFIER = 6.773     # 15,002.2 (Tune::kWyrmkinHealth 15,000)
WANDERER_HEALTH_MODIFIER = 6.773    # 15,002.2 (Tune::kWandererHealth)
SCALEBANE_HEALTH_MODIFIER = 13.545  # 30,002.2 (Tune::kScalebaneHealth)
WYRMKIN_DAMAGE_MODIFIER = 3.25      # Nightmare Wyrmkin 5280's stock DamageModifier
WANDERER_DAMAGE_MODIFIER = 3.0      # Nightmare Wanderer 5283's
SCALEBANE_DAMAGE_MODIFIER = 3.0     # Nightmare Scalebane 5277's

# The looks are V's (_visuals.py SH_HM_*, F-1e): the stock displays 7863 / 181 / 7903, the Lull bar 7982 (magic hands
# only; Sleep's SV 87 is a banned stun-pose State), the drink 830 (no tankard prop), the Cleave 219.

# Stock icons (Spell.dbc SpellIconID of the named spell).
_ICON_SLEEP = 44                    # Sleep 700
_ICON_DRINK = 1309                  # Drink 430
_ICON_CLEAVE = 277                  # Cleave 15284
_ICON_SUNDER = 565                  # Sunder Armor 11597

_SCHOOL_MASK_NORMAL = 1             # the armor "resistance" of MOD_RESISTANCE_PCT
_INTERRUPT_KICK = 0x08              # SPELL_INTERRUPT_FLAG_INTERRUPT: a kick stops it
_PREVENTION_SILENCE = 1
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000         # SpellDefines.h AURA_INTERRUPT_FLAG_CHANGE_MAP: leaving the map

_ADD_FLAGS_EXTRA = FLAGS_EXTRA_NO_XP | FLAGS_EXTRA_DONT_CALL_ASSISTANCE | FLAGS_EXTRA_IGNORE_ALL_ASSISTANCE_CALLS
_KIT = kit_creature(faction=FACTION_SHADE, type=TYPE_DRAGONKIN)


def _heroic_column(entry: int) -> dict:
    """`difficulty_entry_1` once WP-H has predicted or minted the unit's heroic entry; until then none (the brood comes
    on the heroic map only and the script sets its health)."""
    try:
        return {'difficulty_entry_1': heroic_entry(entry)}
    except KeyError:
        return {}


def _brood(entry: int, script: str, health_modifier: float, damage_modifier: float, *, immunity: int = 0) -> dict:
    """A brood add: level 50 elite (rank 1) of his faction, no XP, no loot, both assist flags."""
    return {**_KIT, 'minlevel': LEVEL, 'maxlevel': LEVEL, 'unit_class': 1, 'rank': 1, 'unit_flags': 0,
            'HealthModifier': health_modifier, 'DamageModifier': damage_modifier, 'CreatureImmunitiesId': immunity,
            'detection_range': 0.0, 'lootid': 0, 'pickpocketloot': 0, 'skinloot': 0, 'mingold': 0, 'maxgold': 0,
            'flags_extra': _ADD_FLAGS_EXTRA, 'ScriptName': script, **_heroic_column(entry)}


# --- creatures -------------------------------------------------------------------------------------------------------

nightmare_wyrmkin_302175 = creature_template(
    NIGHTMARE_WYRMKIN, 'Nightmare Wyrmkin',
    **_brood(NIGHTMARE_WYRMKIN, 'npc_shade_hm_wyrmkin_rework', WYRMKIN_HEALTH_MODIFIER, WYRMKIN_DAMAGE_MODIFIER,
             immunity=IMMUNITY_KICKABLE),
)
creature_model(NIGHTMARE_WYRMKIN, display_id=SH_HM_WYRMKIN_CDI)

nightmare_wanderer_302176 = creature_template(
    NIGHTMARE_WANDERER, 'Nightmare Wanderer',
    **_brood(NIGHTMARE_WANDERER, 'npc_shade_hm_wanderer_rework', WANDERER_HEALTH_MODIFIER, WANDERER_DAMAGE_MODIFIER),
)
creature_model(NIGHTMARE_WANDERER, display_id=SH_HM_WANDERER_CDI)

nightmare_scalebane_302177 = creature_template(
    NIGHTMARE_SCALEBANE, 'Nightmare Scalebane',
    **_brood(NIGHTMARE_SCALEBANE, 'npc_shade_hm_scalebane_rework', SCALEBANE_HEALTH_MODIFIER,
             SCALEBANE_DAMAGE_MODIFIER),
)
creature_model(NIGHTMARE_SCALEBANE, display_id=SH_HM_SCALEBANE_CDI)

# --- the Wyrmkin: Lull -----------------------------------------------------------------------------------------------

lull_224160 = spell(
    id=224160, name='Lull', school=School.NATURE, dispel=0, mechanic=0, cast_time_ms=LULL_CAST_MS, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=0,
    effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_SLEEP,
    notes=f'{_D6H}: the Nightmare Wyrmkin (302175) casts it 5 s after it arrives, then every 12 s: a 2.5 s bar, '
          'kickable (InterruptFlags 0x08) and silence-preventable (PreventionType 1; its immunity row 1981 leaves '
          'INTERRUPT and SILENCE open). A counted kick is the reward (BarLatch kickable). Landed, a random player '
          '(the tank included) not asleep and not Restless sleeps 2 s as in a cloud (D6\'s Deep Slumber through '
          'ShadeFight PutToSleep), so they are Restless at the next Waking Nightmare. A Lull that would land in the '
          '2 s before a Nightmare (a shelter, not a cost) waits until a tick after it. The bots\' boss data: interrupt '
          'priority 3, every 12 s. V SH_HM_LULL = 7982, the Polymorph Cast Visual: magic hands only (F-1e).',
    raw_overrides=kit_raw('Lulls a player into a dream.', InterruptFlags=_INTERRUPT_KICK,
                          PreventionType=_PREVENTION_SILENCE, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx4=ATTR4_NO_CAST_LOG, SpellVisualID_1=SH_HM_LULL),
)

# --- the Wanderer: the drink -----------------------------------------------------------------------------------------

drink_the_dream_224161 = self_visual(
    224161, 'Drink the Dream', SH_HM_DRINK,
    f'{_D6H}: the Nightmare Wanderer (302176) walks (5 yd/s) to the nearest Deep Slumber cloud and drinks it: the '
    'cloud goes (D6\'s RemoveCloud; its sleeper sleeps on to the end of the 2 s) and the Wanderer casts this on '
    'itself (triggered). V SH_HM_DRINK = 830: anim 61 and Food_HealEffect_Base, no tankard (F-1e) [unverified on '
    'the dragonspawn model]. Look only.',
    icon=_ICON_DRINK,
)

# --- the Scalebane: Cleave and the armor cut -------------------------------------------------------------------------

cleave_224162 = resolve_copy(
    224162, 'Cleave', School.NORMAL, 'A cleaving strike.',
    f'{_D6H}: the Nightmare Scalebane (302177) every 8 s: a 90 degree, 8 yd Frontal on its tank with a 2 s warning '
    '(TankExempt: the tank is never hit; the armor cut 224164 is the tank\'s): 50% of the reference row on anyone '
    'else in it, with Weakened (tag 1532). Copy of the resolve spell 205001 (Physical).',
    icon=_ICON_CLEAVE,
)

cleave_look_224163 = self_visual(
    224163, 'Cleave', SH_HM_CLEAVE,
    f'{_D6H}: the Scalebane\'s swing as its Cleave resolves, cast on itself (triggered). V SH_HM_CLEAVE = Cleave '
    '15284\'s look (SV 219); 15284 itself is never cast. Look only.',
    icon=_ICON_CLEAVE,
)

sundered_224164 = spell(
    id=224164, name='Sundered', school=School.NORMAL, dispel=0, mechanic=0, attributes=ATTR0_AURA_IS_DEBUFF,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=CAST_RANGE,
    duration_ms=SUNDER_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_RESISTANCE_PCT,
                    base_points=-SUNDER_ARMOR_PCT - 1, die_sides=1, misc_value=_SCHOOL_MASK_NORMAL,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY,
                    potency_excluded='Sundered: a flat armor cut a stack, not a damage or heal value')],
    spell_icon_id=_ICON_SUNDER,
    notes=f'{_D6H}: each Cleave that lands puts a stack on the Scalebane\'s tank (DungeonKit::AddStacks from the '
          'Scalebane): armor -8% a stack for 15 s, refreshed by the next Cleave 8 s later, 5 stacks at most (-40%, the '
          'technical ceiling, logged once, RB-121). The tank\'s answer: face it away and kill it between Nightmares. '
          'Removed at the fight\'s end. Not dispellable.',
    raw_overrides=kit_raw('Armor sundered.', aura_text('Armor sundered.'), CastingTimeIndex=1,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT,
                          AttributesEx4=ATTR4_NO_CAST_LOG, AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP,
                          CumulativeAura=SUNDER_MAX_STACKS),
)

# --- texts (hand SQL in rev_shade_hard_mode_sunken_temple.sql, rendered by _common.creature_text_sql;
# WakeTheDreamerLogic.h WakeTheDreamerTexts names the groups). D6 owns groups 0-9 of 5709, D6H 10 and up. -------------

TEXT_COMMENT = 'Shade of Eranikus (Sunken Temple build D6H)'
TEXTS = [
    yell(10, 'Who wakes the dreamer? No. No! I was not to be woken!'),
    yell(11, 'Come, my children!'),
    yell(12, 'I am awake. And the Nightmare is awake with me.'),
]
