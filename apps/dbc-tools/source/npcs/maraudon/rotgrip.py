"""
Maraudon build D6, Rotgrip (13596), normal and heroic (.agents/plans/maraudon-build/maraudon-build.HANDOFF.md s3.5 D6,
s3.6, s3.11 P1, P3, P5, s10 #27 A; build spec docs/dungeons/maraudon-rework.md "Rotgrip"). WP-D6 owns this file: its
spells sit in 222620-222689, its creatures in 302070-302075 (modules/mod-dungeon-bosses src/Maraudon/MaraudonRework.h);
RotgripLogic.h names the same ids at the same offsets (lib/test_mara_rotgrip.py pins both sides).

- 13596 Rotgrip: WP-S0's binding below (boss_binding: the boss script, SmartAI off, the s3.6 normal HealthModifier,
  immunity 1972, INSTANCE_BIND with both assist flags, detection 12): warrior 48 base 2,062 x 121.242 = 250,001; the
  stock DamageModifier, level, rank and faction stay. One creature_template_columns call per entry (never declare it
  twice): D6 adds nothing to the row. D6's rev drops his two stock SmartAI rows (rule 135).
- 302070 Blood Slick: a slick's look (KIT_HELPER, flat: the Dire Maul blood pool CDI 90980, scale = radius / 6.5 set by
  the script). No heroic template (scenery nobody targets).
- 302071 Young Rotjaw: heroic only (summoned only on heroic: no difficulty entry), level 60, 5,000 health (warrior 60
  base 3,052 x 1.6383; the script sets it too), the stock crocolisk look CDI 2996, npc_young_rotjaw (it hunts by blood
  like him), no XP, both assist flags, no immunity.

Spells. Every number a hit carries is a percent of the reference row (the tank row on the tank): the registry's resolve
copy sets it per target (Snap), the script hits by CastCustomSpell (base point 0, DungeonKit::RefFlatOn). Per-stack
damage is Nature by script (rule 2: no armor on a stack tick). The kick table (s3.5): none (Snap's bar is not
kickable); no dispel (Bleeding and the mark are undispellable and NO_IMMUNITIES).

  222620  Bleeding             the stack (script-set count, no duration; 10 on normal, heroic the counter's 255)
  222621  Bleeding             a stack's 3 s tick: script hit (Nature)
  222622  Puncture             the bite look on his target (SV 372)
  222623  Snap                 the 2 s bar (not kickable)
  222624  Snap                 the 90 degree 12 yd cone: resolve copy (Physical; tag 1301)
  222625  Thrash               the pulse on everyone: script hit (Nature)
  222626  Thrash               the ring on him (SV 1508)
  222627  Frenzied             in blood: +25% damage done, 25% faster attacks (SV 870)
  222628  Blood Frenzy         heroic: +5% damage done a stack, a stack a second in blood (255 ceiling)
  222629  Fatal Bite           the 3 s mark on the lowest player (the bots heal it on to 60%)
  222630  Fatal Bite           the lunge: script hit (Nature; SV 250)
  222631  Fatal Bite           his heal at a landed bite (script base point)
  222632  Young Rotjaw         a Rotjaw's bite look (SV 372)
  222633-222689 spare.

Visual ids are WP-V's once _visuals.py exists (a Shared-file request in D6's report); until then the constants below
are local and carry VISUALS-REPORT's ROTGRIP picks. Every look is unconfirmed until seen in game.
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
    ATTR0_AURA_IS_DEBUFF,
    ATTR0_NO_IMMUNITIES,
    ATTR4_NO_CAST_LOG,
    FLAGS_EXTRA_DONT_CALL_ASSISTANCE,
    FLAGS_EXTRA_IGNORE_ALL_ASSISTANCE_CALLS,
    FLAGS_EXTRA_NO_XP,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    TYPE_BEAST,
    aura_text,
    boss_binding,
    boss_emote,
    cast_bar,
    kit_creature,
    kit_helper,
    kit_raw,
    resolve_copy,
    self_visual,
    timer_aura,
)

ROTGRIP = 13596

rotgrip_13596 = creature_template_columns(ROTGRIP, **boss_binding(ROTGRIP))

_D6 = 'Maraudon build WP-D6 (Rotgrip)'

# --- ids (RotgripLogic.h RotgripSpells: kSpellSlice.first + n) -------------------------------------------------------

SPELL_BLEEDING = 222620
SPELL_BLEED_TICK = 222621
SPELL_PUNCTURE = 222622
SPELL_SNAP_BAR = 222623
SPELL_SNAP_HIT = 222624
SPELL_THRASH = 222625
SPELL_THRASH_LOOK = 222626
SPELL_FRENZIED = 222627
SPELL_BLOOD_FRENZY = 222628
SPELL_FATAL_BITE_MARK = 222629
SPELL_FATAL_BITE = 222630
SPELL_FATAL_BITE_HEAL = 222631
SPELL_ROTJAW_BITE = 222632
SPELLS_USED = 13

NPC_BLOOD_SLICK = 302070
NPC_YOUNG_ROTJAW = 302071
ROTJAW_SCRIPT = 'npc_young_rotjaw'

# --- numbers (RotgripLogic.h Tune; the DT test pins them) -------------------------------------------------------------

STACK_LIMIT = 255                   # CumulativeAura: Tune::kBleedCeiling and kBloodFrenzyCeiling
SNAP_CAST_MS = 2000                 # Tune::kSnapCastMs
FATAL_BITE_WARN_MS = 3000           # Tune::kFatalBiteWarnMs
FRENZIED_DAMAGE_PCT = 25            # Tune::kFrenziedDamagePct
FRENZIED_HASTE_PCT = 25             # Tune::kFrenziedHastePct
BLOOD_FRENZY_PCT = 5                # Tune::kBloodFrenzyPct
SCHOOL_MASK_ALL = 127

HELPER_LEVEL = 48
ROTJAW_LEVEL = 60
ROTJAW_HEALTH_MODIFIER = 1.6383     # warrior 60 base 3,052 x 1.6383 = 5,000 (Tune::kRotjawHealth; the script sets it)
FACTION_MONSTER = 14                # Rotgrip's own faction

_SCRIPT_EXACT = f'{_D6}: an exact amount from the script (CastCustomSpell base point 0, RefFlatOn)'
_FIXED_PCT = f'{_D6}: a flat percent of a stat, not a damage or heal value'
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000

# --- looks (VISUALS-REPORT ROTGRIP picks; WP-V's _visuals.py names them once it exists) -------------------------------

RG_BODY_CDI = 13589                 # stock (albino crocodile)
RG_WHELP_CDI = 2996                 # the Young Rotjaw (stock crocolisk)
RG_BLEED = 12808                    # Jaws of Death's chest State
RG_PUNCTURE = 372                       # Puncture 15976's flash
RG_FATAL_BITE = 250                 # Fatal Bite 16495's
RG_THRASH = 1508                    # Sprint_Cast_Base, about a 7 yd ring
RG_FRENZY = 870                     # the red tint State
RG_POOL_CDI = 90980                 # the Dire Maul blood pool (minted in Dire Maul's patch-M), flat

# Icons of the stock spells each one stands in for (stock Spell.dbc SpellIconID, read 2026-12-17).
_ICON_PUNCTURE = 243                # Puncture 15976 (and Fatal Bite 16495 share it)
_ICON_FATAL_BITE = 243              # Fatal Bite 16495
_ICON_THRASH = 1477                 # Thrash 21919
_ICON_FRENZY = 95                   # Frenzy 8269 (SV 870)

# --- texts (rule 99: boss emotes type 41; hand SQL in rev_rotgrip_maraudon.sql, rendered by
# _common.creature_text_sql(ROTGRIP, TEXTS, TEXT_COMMENT); RotgripLogic.h RotgripTexts names the groups). He has no
# stock text. ----------------------------------------------------------------------------------------------------------

TEXT_COMMENT = 'Rotgrip (Maraudon build D6)'
TEXTS = [
    boss_emote(0, '%s tastes the water and turns toward you.'),
    boss_emote(1, '%s turns on the bloodiest.'),
    boss_emote(2, '%s smells the dying. Heal them!'),
    boss_emote(3, "%s's blood is calling more of them."),
]


# --- helpers ----------------------------------------------------------------------------------------------------------

def _look_on(spell_id: int, name: str, visual: int, notes: str, *, icon: int):
    """Visual only: an instant DUMMY cast (triggered) on a target for the look (the Dire Maul _look_on shape)."""
    return spell(
        id=spell_id, name=name, school=School.NORMAL, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
        cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0,
        duration_ms=0, effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_TARGET_ANY)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(instant=True, SpellVisualID_1=visual, AttributesEx=ATTR1_NO_THREAT,
                              AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG),
    )


def _script_hit(spell_id: int, name: str, desc: str, notes: str, *, icon: int, visual: int = 0):
    """A script hit: SCHOOL_DAMAGE (Nature, rule 2) with the amount the script computes (base point 0)."""
    raw = kit_raw(desc, **RESOLVE_RAW)
    if visual:
        raw['SpellVisualID_1'] = visual
    return spell(
        id=spell_id, name=name, school=School.NATURE, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
        mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
        effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_points=0, die_sides=0,
                        implicit_target_a=TARGET_UNIT_TARGET_ENEMY, potency_excluded=_SCRIPT_EXACT)],
        spell_icon_id=icon, notes=notes, raw_overrides=raw,
    )


# --- the slick's look and the Young Rotjaw ----------------------------------------------------------------------------

_HELPER = kit_helper(kit_creature(faction=FACTION_MONSTER, type=TYPE_BEAST), minlevel=HELPER_LEVEL,
                     maxlevel=HELPER_LEVEL, rank=0, unit_class=1)

blood_slick_302070 = creature_template(NPC_BLOOD_SLICK, 'Blood Slick', **_HELPER)
creature_model(NPC_BLOOD_SLICK, display_id=RG_POOL_CDI)

young_rotjaw_302071 = creature_template(
    NPC_YOUNG_ROTJAW, 'Young Rotjaw',
    **kit_creature(faction=FACTION_MONSTER, type=TYPE_BEAST, minlevel=ROTJAW_LEVEL, maxlevel=ROTJAW_LEVEL,
                   unit_class=1, rank=0, unit_flags=0, DamageModifier=1.0, HealthModifier=ROTJAW_HEALTH_MODIFIER,
                   lootid=0, pickpocketloot=0, skinloot=0, mingold=0, maxgold=0, detection_range=20.0,
                   CreatureImmunitiesId=0, ScriptName=ROTJAW_SCRIPT,
                   flags_extra=FLAGS_EXTRA_NO_XP | FLAGS_EXTRA_DONT_CALL_ASSISTANCE
                   | FLAGS_EXTRA_IGNORE_ALL_ASSISTANCE_CALLS),
)
creature_model(NPC_YOUNG_ROTJAW, display_id=RG_WHELP_CDI)

# --- Bleeding ---------------------------------------------------------------------------------------------------------

bleeding_222620 = spell(
    id=SPELL_BLEEDING, name='Bleeding', school=School.NATURE, dispel=0, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0, die_sides=0,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_PUNCTURE,
    notes=f'{_D6}: the stack Rotgrip hunts by (Blood Scent). The count is the script\'s (AddAura, then SetStackAmount; '
          'reasserted every 1 s, rule 25): Puncture 1, Snap 2 (heroic 3), Thrash 1, a Young Rotjaw\'s bite 1; '
          'Stitched Shut takes one a second off a player above 90% outside every slick. 10 at most on normal; heroic '
          'none (CumulativeAura 255, the ceiling, logged). Each stack ticks 222621. No duration; not dispellable; '
          'NO_IMMUNITIES (a bubble does not wash it). SV 12808 (Jaws of Death\'s chest State). Removed when the '
          'fight ends.',
    raw_overrides=kit_raw('Bleeding into the water.',
                          aura_text('Bleeding into the water. Rotgrip hunts the bloodiest. Healing closes the '
                                    'wounds.'),
                          instant=True, SpellVisualID_1=RG_BLEED, CumulativeAura=STACK_LIMIT,
                          AttributesEx=ATTR1_NO_THREAT | ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG,
                          AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)

bleed_tick_222621 = _script_hit(
    SPELL_BLEED_TICK, 'Bleeding', 'Bleeding into the water.',
    f'{_D6}: every 3 s each bleeding fight player takes 1.5% (heroic 3%) of the reference row a stack (the tank row on '
    'the tank), cast (triggered) by Rotgrip with the amount the script computes. Nature (rule 2).',
    icon=_ICON_PUNCTURE,
)

# --- Puncture ---------------------------------------------------------------------------------------------------------

puncture_222622 = _look_on(
    SPELL_PUNCTURE, 'Puncture', RG_PUNCTURE,
    f'{_D6}: every 6 s on his target in reach: the bite\'s look (SV 372, Puncture 15976\'s). The stack and the 4 yd '
    'Blood Slick under the target are the script\'s (heroic: a Young Rotjaw at its edge).', icon=_ICON_PUNCTURE,
)

# --- Snap -------------------------------------------------------------------------------------------------------------

snap_bar_222623 = cast_bar(
    SPELL_SNAP_BAR, 'Snap', SNAP_CAST_MS, 'Rotgrip turns and snaps.',
    f'{_D6}: 8 s, then every 12 s: the 2 s bar while the registry cone (222624, tag 1301) fixed on a random fight '
    'player\'s bearing waits to land. Not kickable (the kick table: none).', icon=_ICON_FATAL_BITE,
)

snap_hit_222624 = resolve_copy(
    SPELL_SNAP_HIT, 'Snap', School.NORMAL, 'Bitten by Rotgrip.',
    f'{_D6}: the 90 degree 12 yd cone at the bar\'s end: 40% (heroic 70%) of the reference row, the tank row on the '
    'tank, no Weakened (2, heroic 3, Bleeding stacks and a Blood Slick under each victim stand in for it). Copy of '
    'the resolve spell (Physical).', icon=_ICON_FATAL_BITE,
)

# --- Thrash -----------------------------------------------------------------------------------------------------------

thrash_222625 = _script_hit(
    SPELL_THRASH, 'Thrash', 'Rotgrip thrashes in the water.',
    f'{_D6}: every 20 s, everyone in the fight within 60 yd, the tank included: 6% (heroic 12%) of the reference row '
    '(the tank row on the tank) and a Bleeding stack each. Heroic: every slick 1 yd wider. Nature (rule 2: an exact '
    'percent).', icon=_ICON_THRASH,
)

thrash_look_222626 = self_visual(
    SPELL_THRASH_LOOK, 'Thrash', RG_THRASH,
    f'{_D6}: the ring on him as Thrash pulses (SV 1508, Sprint_Cast_Base, about 7 yd). Visual only.', icon=_ICON_THRASH,
)

# --- Frenzied and Blood Frenzy ----------------------------------------------------------------------------------------

frenzied_222627 = spell(
    id=SPELL_FRENZIED, name='Frenzied', school=School.NORMAL, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=-1,
    effects=[
        Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_DONE, base_points=FRENZIED_DAMAGE_PCT,
               die_sides=0, misc_value=SCHOOL_MASK_ALL, implicit_target_a=TARGET_UNIT_CASTER,
               potency_excluded=_FIXED_PCT),
        Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_MELEE_HASTE, base_points=FRENZIED_HASTE_PCT,
               die_sides=0, implicit_target_a=TARGET_UNIT_CASTER, potency_excluded=_FIXED_PCT),
    ],
    spell_icon_id=_ICON_FRENZY,
    notes=f'{_D6}: on Rotgrip (and a Young Rotjaw) while his body touches a Blood Slick (checked every 1 s): +25% '
          'damage done and 25% faster attacks; removed when he leaves the blood. SV 870 (the red tint State).',
    raw_overrides=kit_raw('Damage done and attack speed increased.',
                          aura_text('Frenzied by the blood in the water.'), instant=True, SpellVisualID_1=RG_FRENZY,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

blood_frenzy_222628 = spell(
    id=SPELL_BLOOD_FRENZY, name='Blood Frenzy', school=School.NORMAL, dispel=0, mechanic=0,
    attributes=ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_DONE,
                    base_points=BLOOD_FRENZY_PCT, die_sides=0, misc_value=SCHOOL_MASK_ALL,
                    implicit_target_a=TARGET_UNIT_CASTER, potency_excluded=_FIXED_PCT)],
    spell_icon_id=_ICON_FRENZY,
    notes=f'{_D6}: heroic. A stack each second Rotgrip (or a Young Rotjaw) stands in blood: +5% damage done a stack, '
          'no design cap (CumulativeAura 255, the ceiling, logged); all lost when he leaves the blood. The count is '
          'the script\'s (SetStackAmount).',
    raw_overrides=kit_raw('Damage done increased.', aura_text('Maddened by the blood. Hits harder the longer it '
                                                              'stays.'),
                          instant=True, CumulativeAura=STACK_LIMIT, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)

# --- Fatal Bite -------------------------------------------------------------------------------------------------------

fatal_bite_mark_222629 = timer_aura(
    SPELL_FATAL_BITE_MARK, 'Fatal Bite', FATAL_BITE_WARN_MS, 'Rotgrip smells your blood.',
    aura_text('Rotgrip smells the dying. Get healed now.'),
    f'{_D6}: the 3 s mark on the lowest fight player at or below 35% as he roars (line 2): at its end, if that player '
    'is still at or below 35%, Fatal Bite (222630) lands. The bots\' HealUntil entry heals its carrier on to 60%. Not '
    'dispellable, NO_IMMUNITIES.', icon=_ICON_FATAL_BITE,
)

fatal_bite_222630 = _script_hit(
    SPELL_FATAL_BITE, 'Fatal Bite', 'Rotgrip lunges at the dying.',
    f'{_D6}: the lunge on the marked player still at or below 35%: 50% (heroic 150%) of the reference row (the tank '
    'row on the tank); he heals 5% (heroic 10%) of his health (222631). At most once per 15 s. SV 250 (Fatal Bite '
    '16495\'s). Nature (an exact percent).', icon=_ICON_FATAL_BITE, visual=RG_FATAL_BITE,
)

fatal_bite_heal_222631 = spell(
    id=SPELL_FATAL_BITE_HEAL, name='Fatal Bite', school=School.NATURE, dispel=0, mechanic=0,
    attributes=ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=0,
    effects=[Effect(type=EffectType.HEAL, base_points=0, die_sides=0, implicit_target_a=TARGET_UNIT_CASTER,
                    potency_excluded=_SCRIPT_EXACT)],
    spell_icon_id=_ICON_FATAL_BITE,
    notes=f'{_D6}: his heal when a Fatal Bite lands: 5% (heroic 10%) of his maximum health, the amount from the '
          'script (CastCustomSpell base point 0).',
    raw_overrides=kit_raw('Rotgrip feeds.', instant=True, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)

# --- the Young Rotjaw's bite ------------------------------------------------------------------------------------------

rotjaw_bite_222632 = _look_on(
    SPELL_ROTJAW_BITE, 'Young Rotjaw', RG_PUNCTURE,
    f'{_D6}: heroic. A Young Rotjaw\'s bite every 6 s on its target in reach: the look (SV 372); the Bleeding stack is '
    'the boss script\'s (one caster for every stack). No slick.', icon=_ICON_PUNCTURE,
)
