"""
Dire Maul build WP-S0: the instance's own ids (.agents/plans/dire-maul-build/dire-maul-build.HANDOFF.md s3.2, s3.3,
s7 #15 A, #16 A). The shared slice 217160-217219 (kSpellsShared of modules/mod-dungeon-bosses
src/DireMaul/DireMaulRework.h) is S0's, then the orchestrator's:

  217160         reserved: a script-applied Weakened copy (s3.5 rule 22), if a WP needs one beyond the registry's own
  217161-217165  the favor buffs (s7 #16 A), one per henchman who yields, by favor order: Mol'dar, Kreeg, Fengus,
                 Slip'kik, Kromcrush. The instance (instance_dire_maul_rework.cpp ApplyFavorBuffs) puts each on every
                 living player standing in the North wing while the favor is held and King Gordok is not dead (s7 #16
                 A, R11 A: every 2 s and at the zone-in; taken off a player who leaves North, never taken at the
                 King's death, only not put on again). They persist through death, end on a map change and cannot be
                 canceled. Values (S0 Q1, R12): Stamina +10%, Haste +5%, attack power +5%, spell crit +3%,
                 Versatility +3%.
  217166         Fel-ripe Glow: the ripe pod's fel ring, a lasting aura on the glow stalker 301620 under each ripe pod
  217167         Fel-ripe Burst: the pod's use (one cast by the stalker on itself, visual only)
  217168-217219  spare

Creature 301620 is the glow stalker (the shared range 301620-301629 is S0's and KT-DM's; S0 takes 301620 only).
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import ATTR1_NO_THREAT, self_visual
from lib.dsl.registry import creature_model, creature_template, spell

from ._common import (
    ATTR4_NO_CAST_LOG,
    DISPLAY_INVISIBLE_STALKER,
    KIT_HELPER,
    NPC_FEL_RIPE_GLOW,
    SPELL_FEL_RIPE_BURST,
    SPELL_FEL_RIPE_GLOW,
    SPELL_FENGUS_FEROCITY,
    SPELL_KREEGS_ROUND,
    SPELL_KROMCRUSHS_ORDERS,
    SPELL_MOLDARS_MOXIE,
    SPELL_SLIPKIKS_SAVVY,
    TARGET_UNIT_CASTER,
    kit_raw,
)
from ._visuals import AZ_POD_ACTIVE, AZ_POD_RIPE

_S0 = 'Dire Maul build, the shared slice (WP-S0)'
_ATTR0_NO_AURA_CANCEL = 0x80000000
_ATTR3_ALLOW_AURA_WHILE_DEAD = 0x00100000
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000
_STAT_STAMINA = 2
_CR_VERSATILITY = 21                    # lib/dsl/constants.py CombatRating.VERSATILITY
_AURA_MOD_RANGED_ATTACK_POWER_PCT = 167

_ICON_STAMINA = 1934                    # Commanding Shout 469
_ICON_KEG = 1460                        # Brewfest - Throw Keg
_ICON_BATTLE_SHOUT = 456                # Battle Shout 6673
_ICON_PRECISION = 126                   # Precision
_ICON_COMMANDING = 332                  # Commanding Shout 22440
_ICON_FEL = 2299                        # Felfire 35767


def _aura(aura, value: int, misc: int = 0) -> Effect:
    """A lasting aura on the caster (the instance AddAuras it on the player): `value` as shown (BasePoints value - 1
    with DieSides 1)."""
    return Effect(type=EffectType.APPLY_AURA, apply_aura=aura, base_points=value - 1, misc_value=misc,
                  implicit_target_a=TARGET_UNIT_CASTER)


def _favor_buff(spell_id: int, name: str, effects: list[Effect], icon: int, desc: str, henchman: str):
    return spell(
        id=spell_id, name=name, school=School.NORMAL, dispel=0, mechanic=0, attributes=_ATTR0_NO_AURA_CANCEL,
        cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
        duration_ms=-1, effects=effects, spell_icon_id=icon,
        notes=f'{_S0}: the favor buff of {henchman} (s7 #16 A). On every living player in the North wing while the '
              'favor is held and King Gordok is not dead (R11 A: the instance AddAuras it every 2 s and at the '
              'zone-in, and takes it off a player who leaves North). Persists through death, ends on a map change, '
              'not cancelable. Values: S0 Q1 with R12 (Kromcrush 3%).',
        raw_overrides=kit_raw(desc, desc, instant=True, AttributesEx=ATTR1_NO_THREAT,
                              AttributesEx3=_ATTR3_ALLOW_AURA_WHILE_DEAD, AttributesEx4=ATTR4_NO_CAST_LOG,
                              AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
    )


moldars_moxie_217161 = _favor_buff(
    SPELL_MOLDARS_MOXIE, "Mol'dar's Moxie",
    [_aura(AuraType.MOD_TOTAL_STAT_PERCENTAGE, 10, _STAT_STAMINA)], _ICON_STAMINA,
    "Guard Mol'dar stands aside for you. Stamina increased by 10%.", "Guard Mol'dar")

kreegs_round_217162 = _favor_buff(
    SPELL_KREEGS_ROUND, "Kreeg's Round",
    [_aura(AuraType.HASTE_ALL, 5)], _ICON_KEG,
    'Stomper Kreeg is buying. Haste increased by 5%.', 'Stomper Kreeg')

fengus_ferocity_217163 = _favor_buff(
    SPELL_FENGUS_FEROCITY, "Fengus's Ferocity",
    [_aura(AuraType.MOD_ATTACK_POWER_PCT, 5), _aura(_AURA_MOD_RANGED_ATTACK_POWER_PCT, 5)], _ICON_BATTLE_SHOUT,
    'Guard Fengus cheers you on. Attack power increased by 5%.', 'Guard Fengus')

slipkiks_savvy_217164 = _favor_buff(
    SPELL_SLIPKIKS_SAVVY, "Slip'kik's Savvy",
    [_aura(AuraType.MOD_SPELL_CRIT_CHANCE, 3)], _ICON_PRECISION,
    "Guard Slip'kik shows you the angles. Spell critical strike chance increased by 3%.", "Guard Slip'kik")

kromcrushs_orders_217165 = _favor_buff(
    SPELL_KROMCRUSHS_ORDERS, "Kromcrush's Orders",
    [_aura(AuraType.MOD_CUSTOM_STAT_PCT, 3, 1 << _CR_VERSATILITY)], _ICON_COMMANDING,
    'Captain Kromcrush tells his men to make way. Versatility increased by 3%.', 'Captain Kromcrush')

fel_ripe_glow_217166 = spell(
    id=SPELL_FEL_RIPE_GLOW, name='Fel-ripe Glow', school=School.NORMAL, dispel=0, mechanic=0,
    attributes=_ATTR0_NO_AURA_CANCEL, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_FEL,
    notes=f'{_S0}: the ripe pod\'s fel ring (s7 #15 A, F38): a lasting DUMMY aura the instance AddAuras on the glow '
          'stalker 301620 under each of the five ripe pods (heroic); removed at the pod\'s use. Visual only (V\'s '
          'AZ_POD_RIPE state kit).',
    raw_overrides=kit_raw(instant=True, SpellVisualID_1=AZ_POD_RIPE, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)

fel_ripe_burst_217167 = self_visual(
    SPELL_FEL_RIPE_BURST, 'Fel-ripe Burst', AZ_POD_ACTIVE,
    f'{_S0}: the pod\'s use (the East hard mode armed): one cast by the glow stalker on itself, visual only (V\'s '
    'AZ_POD_ACTIVE); the stalker despawns 3 s later.',
    icon=_ICON_FEL, school=School.NATURE,
)

fel_ripe_glow_301620 = creature_template(
    NPC_FEL_RIPE_GLOW, 'Fel-ripe Glow', **{**KIT_HELPER, 'minlevel': 58, 'maxlevel': 58, 'rank': 0, 'unit_class': 1},
)
creature_model(NPC_FEL_RIPE_GLOW, display_id=DISPLAY_INVISIBLE_STALKER)
