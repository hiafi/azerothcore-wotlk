"""
Dire Maul build D4H: The Nightmare Grove, Alzzin the Wildshaper's heroic hard mode (AZ11 to AZ19;
.agents/plans/dire-maul-build/dire-maul-build.HANDOFF.md s3.5 D4H digest, s3.7, s7 #15 A and #29 A; build spec
docs/dungeons/dire-maul-1-east.md "Hard mode" 806-889 and the Build spec's HM column 944-1031). WP-D4H owns this file:
the spells 217500-217511 (DireMaulRework.h kSpellsNightmareGrove 217500-217599; AlzzinHardModeLogic.h names the same
ids) and the creatures 301650-301653 (AlzzinLogic.h kCreaturesNightmareGrove 301650-301654; 301654 spare). The engine
side is modules/mod-dungeon-bosses src/DireMaul/alzzin_hard_mode.cpp (the package D4's boss_alzzin_rework.cpp asks
for at an armed pull). Turned is KT-DM's 217220 (kit.py), not declared here.

- 301650 Ironbark's Dream: AZ15 the 6 yd bloom, the nature disc (WP-V's DISPLAY_DREAM_DISC 90850) at disc_scale(6);
  a not selectable helper the script summons for 10 s.
- 301651 Ironbark the Redeemed: AZ15 his voice, an invisible helper at the bloom for 6 s that yells creature_text
  group 0 (the rev rev_alzzin_hard_mode_dire_maul.sql).
- 301652 Fel Seep: AZ12 a patch's look carrier (the registry ZoneSet circle is the hit).
- 301653 Fel Meteor: AZ18 the landing's look carrier.

Spells. Fel Seep and Thorn Blades are mod-boss-mechanics registry hits through dungeon copies of the resolve spell;
Bonds, the Meteor and the Lash take the script's value (CastCustomSpell, RefFlatOn); the rest are auras and looks:

  217500  Corruption              AZ11 the meter: a DUMMY debuff stacking to 100 (the script sets the count)
  217501  Fel Seep                AZ12 a patch's tick: 30% Fire a second (resolve copy)
  217502  Fel Seep                AZ12 the patch's look on its stalker (21.5 s)
  217503  The Satyr's Gift        AZ13 +50% damage and healing for 20 s
  217504  Ironbark's Dream        AZ15 a seat's ward: no Corruption for 10 s
  217505  Thorn Blades            AZ16 the line: 90% Physical (resolve copy)
  217506  Thorn Blades            AZ16 the 3 s mark over the pair (4.5 s: the mark and the locked line)
  217507  Bonds of the Vine       AZ17 the tether's look and icon on both (30 s, the script removes it)
  217508  Bonds of the Vine       AZ17 10% Nature a second apart (the script's value)
  217509  Fel Meteor              AZ18 the share: 200% Fire split (the script's value)
  217510  Fel Meteor              AZ18 the impact's look on its stalker
  217511  Lash                    AZ19 a tendril's lash: 30% Nature (the script's value)
  217512-217599 spare

Visual ids are WP-V's (._visuals AZ_*, DISPLAY_*); every look is unconfirmed until seen in game. Texts are in the rev.
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.registry import creature_model, creature_template, spell

from ._common import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR0_NO_IMMUNITIES,
    ATTR3_IGNORE_CASTER_MODIFIERS,
    ATTR4_NO_CAST_LOG,
    DISPLAY_INVISIBLE_STALKER,
    KIT_HELPER,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    kit_raw,
    resolve_copy,
)
from ._visuals import (
    AZ_BOND,
    AZ_CORRUPTION,
    AZ_FEL_SEEP,
    AZ_GIFT,
    AZ_MARK,
    AZ_METEOR,
    DISPLAY_DREAM_DISC,
    disc_scale,
)

DREAM_BLOOM = 301650
IRONBARK_VOICE = 301651
FEL_SEEP_STALKER = 301652
FEL_METEOR_STALKER = 301653

# Spell ids (AlzzinHardModeLogic.h GroveSpells).
(CORRUPTION, FEL_SEEP, FEL_SEEP_LOOK, SATYRS_GIFT, IRONBARKS_DREAM, THORN_BLADES, THORN_MARK, BONDS, BONDS_DAMAGE,
 FEL_METEOR, METEOR_LOOK, LASH) = range(217500, 217512)

_D4H = 'Dire Maul build WP-D4H (The Nightmare Grove, Alzzin\'s hard mode)'
_SCRIPT_BP = 'Dire Maul D4H: the amount is the script\'s base point (a percent of a reference), not a potency value'

_ATTR0_DO_NOT_DISPLAY = 0x00000080
_ATTR0_DO_NOT_LOG = 0x00000100
_ATTR0_CANT_CANCEL = 0x80000000
_ATTR1_NO_REDIRECTION = 0x00000008
_ATTR1_NO_REFLECTION = 0x00000080
_ATTR1_NO_THREAT = 0x00000400
_ATTR2_IGNORE_LINE_OF_SIGHT = 0x00000004
_ATTR3_ALWAYS_HIT = 0x00040000
_ATTR3_NOT_A_PROC = 0x00000200

_TARGET_UNIT_TARGET_ENEMY = 6
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000
_SCHOOL_MASK_ALL = 127
_DEFENSE_MAGIC = 1

# Icons (the working-copy Spell.dbc, 2026-12-07).
_ICON_CORRUPTION = 313              # Corruption 172
_ICON_FELFIRE = 2299                # Felfire 35769
_ICON_FEL_RAGE = 1930               # Fel Rage 40604
_ICON_TRANQUILITY = 100             # Tranquility 740
_ICON_ROOTS = 20                    # Entangling Roots 339
_ICON_CHAINS = 1540                 # Chains of Kel'Thuzad 28410
_ICON_METEOR = 184                  # Meteor 24340
_ICON_INSECT_SWARM = 1771           # Insect Swarm 5570 (a green Nature hit)

# Numbers (AlzzinHardModeLogic.h Tune; lib/test_dire_maul_alzzin_hard_mode.py pins them).
_CORRUPTION_MAX = 100               # kCorruptionMax
_SEEP_LIFE_MS = 20000               # kSeepLifeMs
_SEEP_WARN_MS = 1500                # kSeepWarnMs
_GIFT_MS = 20000                    # kGiftMs
_GIFT_PCT = 50                      # kGiftPct
_DREAM_WARD_MS = 10000              # kDreamWardMs
_DREAM_RADIUS_YD = 6.0              # kDreamRadiusYd
_BLADES_MARK_MS = 3000              # kBladesMarkMs
_BLADES_LOCK_MS = 1500              # kBladesLockMs
_BONDS_MS = 30000                   # kBondsMaxMs

_FOREVER_MS = -1

# --- creatures --------------------------------------------------------------------------------------------------------

_HELPER = {**KIT_HELPER, 'minlevel': 60, 'maxlevel': 60, 'rank': 0, 'unit_class': 1, 'ScriptName': ''}

dream_bloom_301650 = creature_template(DREAM_BLOOM, 'Ironbark\'s Dream', **_HELPER)
creature_model(DREAM_BLOOM, display_id=DISPLAY_DREAM_DISC, scale=disc_scale(_DREAM_RADIUS_YD))

ironbark_voice_301651 = creature_template(IRONBARK_VOICE, 'Ironbark the Redeemed', **_HELPER)
creature_model(IRONBARK_VOICE, display_id=DISPLAY_INVISIBLE_STALKER)

fel_seep_stalker_301652 = creature_template(FEL_SEEP_STALKER, 'Fel Seep', **_HELPER)
creature_model(FEL_SEEP_STALKER, display_id=DISPLAY_INVISIBLE_STALKER)

fel_meteor_stalker_301653 = creature_template(FEL_METEOR_STALKER, 'Fel Meteor', **_HELPER)
creature_model(FEL_METEOR_STALKER, display_id=DISPLAY_INVISIBLE_STALKER)

# --- builders ---------------------------------------------------------------------------------------------------------


def _look(spell_id: int, name: str, visual: int, icon: int, duration_ms: int, notes: str, *, target: int,
          debuff: bool = False, aura_desc: str = '', desc: str = ''):
    """A DUMMY aura that carries a look (its StateKit plays while the aura is up). No dispel type; lands through
    immunities; dropped on a map change. A debuff shows on the frame; anything else is hidden."""
    attributes = ATTR0_NO_IMMUNITIES | (ATTR0_AURA_IS_DEBUFF if debuff else (_ATTR0_DO_NOT_DISPLAY | _ATTR0_DO_NOT_LOG))
    raw = kit_raw(desc, aura_desc, CastingTimeIndex=1, AttributesEx=_ATTR1_NO_THREAT,
                  AttributesEx4=ATTR4_NO_CAST_LOG, AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP)
    if visual:
        raw['SpellVisualID_1'] = visual
    return spell(
        id=spell_id, name=name, school=School.NORMAL, dispel=0, mechanic=0, attributes=attributes, cast_time_ms=0,
        cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0,
        range_yards=RANGE_SELF if target == TARGET_UNIT_CASTER else 100.0, duration_ms=duration_ms,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                        implicit_target_a=target)],
        spell_icon_id=icon, notes=notes, raw_overrides=raw,
    )


def _hit(spell_id: int, name: str, school: School, icon: int, desc: str, notes: str, *, visual: int = 0):
    """A hit whose amount is the script's base point (CastCustomSpell with RefFlatOn): no caster modifiers, never
    missed, redirected or reflected, through line of sight, no proc."""
    raw = kit_raw(desc, instant=True, DefenseType=_DEFENSE_MAGIC,
                  AttributesEx=_ATTR1_NO_THREAT | _ATTR1_NO_REDIRECTION | _ATTR1_NO_REFLECTION,
                  AttributesEx2=_ATTR2_IGNORE_LINE_OF_SIGHT,
                  AttributesEx3=ATTR3_IGNORE_CASTER_MODIFIERS | _ATTR3_ALWAYS_HIT | _ATTR3_NOT_A_PROC,
                  AttributesEx4=ATTR4_NO_CAST_LOG)
    if visual:
        raw['SpellVisualID_1'] = visual
    return spell(
        id=spell_id, name=name, school=school, dispel=0, mechanic=0, cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
        effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_points=0, die_sides=0,
                        implicit_target_a=_TARGET_UNIT_TARGET_ENEMY, potency_excluded=_SCRIPT_BP)],
        spell_icon_id=icon, notes=notes, raw_overrides=raw,
    )


# --- AZ11 Corruption --------------------------------------------------------------------------------------------------

corruption_217500 = spell(
    id=CORRUPTION, name='Corruption', school=School.SHADOW, dispel=0, mechanic=0,
    attributes=ATTR0_NO_IMMUNITIES | ATTR0_AURA_IS_DEBUFF, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=_FOREVER_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_CORRUPTION,
    notes=f'{_D4H}, AZ11: the Corruption meter, one stack per point (0 to 100; DungeonKit::AddStacks with Alzzin as '
          'the caster, CumulativeAura 100). The script\'s meter is the truth and reasserts the count every second '
          '(rule 25): 33 starts Fel Seep, 66 the Satyr\'s Gift, 100 turns the player (Turned 217220). The bots\' '
          'Ordering reads the stacks (the Dream most first, the Meteor least first, a Shard capped at 51). No '
          'dispel type, through immunities, off on a map change. WP-V\'s SV 94007 (Corruption\'s shadow dots).',
    raw_overrides=kit_raw('Corrupted by the Felvine. At 33, Fel Seep; at 66, the Satyr\'s Gift; at 100, Turned.',
                          'Corrupted by the Felvine: one stack per point.',
                          CastingTimeIndex=1, CumulativeAura=_CORRUPTION_MAX, SpellVisualID_1=AZ_CORRUPTION,
                          AttributesEx=_ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG,
                          AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)

# --- AZ12 Fel Seep ----------------------------------------------------------------------------------------------------

fel_seep_217501 = resolve_copy(
    FEL_SEEP, 'Fel Seep', School.FIRE, 'Fel fire seeps from the corrupted.',
    f'{_D4H}, AZ12: a Fel Seep patch\'s tick, 30% of the reference row a second (the tank row on the tank) to whoever '
    'stands in its 3 yd circle, and 5 Corruption. The circles are one registry ZoneSet (tag 508, 1 s tick); a player '
    'at 33 or more drops one under himself every 5 s, live 1.5 s later for 20 s.',
    icon=_ICON_FELFIRE,
)

fel_seep_look_217502 = _look(
    FEL_SEEP_LOOK, 'Fel Seep', AZ_FEL_SEEP, _ICON_FELFIRE, _SEEP_WARN_MS + _SEEP_LIFE_MS,
    f'{_D4H}, AZ12: the patch\'s look on its stalker 301652 (cast on itself, triggered) for the warning and the '
    'patch\'s life (21.5 s). WP-V\'s fel ground state 90855 (fallback: the registry\'s green ring alone). At most 24 '
    'look stalkers live (rule 48); the circles never stop.',
    target=TARGET_UNIT_CASTER,
)

# --- AZ13 the Satyr's Gift --------------------------------------------------------------------------------------------

satyrs_gift_217503 = spell(
    id=SATYRS_GIFT, name='The Satyr\'s Gift', school=School.SHADOW, dispel=0, mechanic=0,
    attributes=ATTR0_NO_IMMUNITIES | _ATTR0_CANT_CANCEL, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=_GIFT_MS,
    effects=[
        Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_DONE, base_points=_GIFT_PCT,
               die_sides=0, misc_value=_SCHOOL_MASK_ALL, implicit_target_a=TARGET_UNIT_TARGET_ANY,
               potency_excluded='The Satyr\'s Gift: a flat damage percent, not a damage value'),
        Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_HEALING_DONE_PERCENT, base_points=_GIFT_PCT,
               die_sides=0, implicit_target_a=TARGET_UNIT_TARGET_ANY,
               potency_excluded='The Satyr\'s Gift: a flat healing percent, not a heal value'),
    ],
    spell_icon_id=_ICON_FEL_RAGE,
    notes=f'{_D4H}, AZ13: at 66 Corruption, +50% damage and healing for 20 s (Alzzin adds it, Unit::AddAura). When it '
          'runs out the meter jumps to 100 and the player is Turned, unless an Ironbark\'s Dream seat cleansed it '
          'while it ran (the buff stays either way; designer question 1). Cannot be cancelled; no dispel type. '
          'SV 7481.',
    raw_overrides=kit_raw('The first satyr\'s power, for a price.',
                          'Damage and healing done increased by $s1%. When it ends, Corruption jumps to 100 unless '
                          'Ironbark\'s Dream cleansed you.', CastingTimeIndex=1, SpellVisualID_1=AZ_GIFT,
                          AttributesEx=_ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG,
                          AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)

# --- AZ15 Ironbark's Dream --------------------------------------------------------------------------------------------

ironbarks_dream_217504 = spell(
    id=IRONBARKS_DREAM, name='Ironbark\'s Dream', school=School.NATURE, dispel=0, mechanic=0,
    attributes=ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=100.0, duration_ms=_DREAM_WARD_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_TRANQUILITY,
    notes=f'{_D4H}, AZ15: a Dream seat\'s ward. Stepping into the bloom (one of 3 seats) sets Corruption to 0, lifts '
          'a running Satyr\'s Gift\'s cost, and wards 10 s (the script refuses every gain while it lasts; the bots\' '
          'Dream Soak excludes its holders). A shown buff; no visual (the bloom is the look).',
    raw_overrides=kit_raw('Ironbark\'s dream holds the rot at bay.', 'Immune to Corruption.', CastingTimeIndex=1,
                          AttributesEx=_ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG,
                          AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)

# --- AZ16 Thorn Blades ------------------------------------------------------------------------------------------------

thorn_blades_217505 = resolve_copy(
    THORN_BLADES, 'Thorn Blades', School.NORMAL, 'Thorns erupt along the line.',
    f'{_D4H}, AZ16: the locked line through the two marked players, 10 yd past each, 3 yd wide: 90% of the reference '
    'row (the tank row on the tank) and 25 Corruption, 1.5 s after it locks. Every tendril it crosses is severed '
    '(AlzzinFight::SeverTendrilsOnLine). Registry tag 503.',
    icon=_ICON_ROOTS,
)

thorn_mark_217506 = _look(
    THORN_MARK, 'Thorn Blades', AZ_MARK, _ICON_ROOTS, _BLADES_MARK_MS + _BLADES_LOCK_MS,
    f'{_D4H}, AZ16: the mark over the pair (Alzzin adds it): 3 s to stand where the line should go, then the line '
    'locks and erupts 1.5 s later (4.5 s in all). WP-V\'s red cat mark 90903.',
    target=TARGET_UNIT_TARGET_ANY, debuff=True, aura_desc='Thorns will erupt in a line through you and your partner.',
)

# --- AZ17 Bonds of the Vine -------------------------------------------------------------------------------------------

bonds_217507 = _look(
    BONDS, 'Bonds of the Vine', AZ_BOND, _ICON_CHAINS, _BONDS_MS,
    f'{_D4H}, AZ17: the tether\'s look and icon on both players (the tank and one other; Alzzin adds it, the script '
    'removes it when they meet, one is lost or Turned, or after 30 s). WP-V\'s SV 94005 (fallback 14876). The look '
    'is a state on each, not a drawn beam: unconfirmed in game.',
    target=TARGET_UNIT_TARGET_ANY, debuff=True,
    aura_desc='Bound to another. More than 5 yards apart: Nature damage and Corruption every second.',
)

bonds_damage_217508 = _hit(
    BONDS_DAMAGE, 'Bonds of the Vine', School.NATURE, _ICON_CHAINS, 'The Vine pulls taut.',
    f'{_D4H}, AZ17: each second after a 2 s grace that the bound pair stand more than 5 yd apart, 10% of the '
    'reference row to each (and 3 Corruption). The script sets the value (CastCustomSpell, RefFlatOn), triggered.',
)

# --- AZ18 Fel Meteor --------------------------------------------------------------------------------------------------

fel_meteor_217509 = _hit(
    FEL_METEOR, 'Fel Meteor', School.FIRE, _ICON_METEOR, 'A fel meteor crashes down.',
    f'{_D4H}, AZ18: 8 yd on a player\'s spot, 4 s: 200% of the reference row split among the bodies inside, and 45 '
    'Corruption split the same way (15 each for 3); nobody inside, 100% to everyone and no Corruption. The script '
    'judges the circle at the impact and sets each share (CastCustomSpell, RefFlatOn).',
)

meteor_look_217510 = spell(
    id=METEOR_LOOK, name='Fel Meteor', school=School.FIRE, attributes=_ATTR0_DO_NOT_DISPLAY | _ATTR0_DO_NOT_LOG,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=0, effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_METEOR,
    notes=f'{_D4H}, AZ18: the impact\'s look, the stalker 301653 on itself at the impact (triggered). SV 7479 '
          '(fallback: the fel spot 90371). Look only; unconfirmed in game.',
    raw_overrides=kit_raw(instant=True, SpellVisualID_1=AZ_METEOR, AttributesEx4=ATTR4_NO_CAST_LOG),
)

# --- AZ19 the Heir's Lash ---------------------------------------------------------------------------------------------

lash_217511 = _hit(
    LASH, 'Lash', School.NATURE, _ICON_INSECT_SWARM, 'The Felvine lashes out.',
    f'{_D4H}, AZ19 (phase 3, the Heir, from 30%): every 3 s each grown tendril lashes the player nearest its tip, '
    '30% of the reference row and 5 Corruption. Cast by its Node (the boss when the Node is gone) with Alzzin as '
    'the original caster; the script sets the value. No visual found yet (the hit is the cue).',
)
