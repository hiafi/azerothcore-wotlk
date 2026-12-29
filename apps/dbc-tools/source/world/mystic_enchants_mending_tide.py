"""
Classless enchants W9, Mending Tide: the spells
(`.agents/plans/classless-fusions/classless-fusions.TANK-HEALER-MAPPING.md` section 5, Mending Tide (shaman epic)). Ids,
numbers and definitions: `lib/mystic_enchants_w9/mending_tide.py`. Shared pieces: `lib/mystic_enchants_kit.py`. Scripts:
`src/server/scripts/Custom/custom_enchant_mending_tide.cpp`.

- 228040: the hidden aura of the slotted enchant. Its `spell_proc` row sees the player's own Riptide casts; the
  triggered copies (Rip Current, Low Tide) stay out. Its removal takes Mending Tides and the Improved Chain Heal buff
  202671 it granted away.
- 228041 Mending Tides: 6 sec on one ally at a time (LIMIT_N), a wave every 2 sec, cast by its script.
- 228042: the heal of a wave on one ally, an ordinary Nature heal that can crit.
- 228043 Mending Chains: +15% healing taken from the caster's Chain Heal (aura 283), 3 sec.

None of the three carries a class bit: Riptide's would let Chain Heal consume Mending Tides.
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import kit_raw
from lib.dsl.registry import custom_attr, pot_text, procs_on, scripted_by, spell
from lib.mystic_enchants_w9 import mending_tide as P

FAMILY_SHAMAN = 11
CHAIN_HEAL_D0 = 0x100               # Chain Heal and its old ranks, nothing else
RIPTIDE_D2 = 0x10                   # Riptide, nothing else
ATTR3_DOT_STACKING_RULE = 0x80      # two casters' do not replace each other, as Tidal Force 202673
ATTR5_LIMIT_N = 0x20                # one target per caster
DEFENSE_MAGIC = 1
SPELL_LEVEL = 30                    # Riptide's, the potency anchor
VISUAL_WAVE = 7923                  # the heal of Earth Shield 379
PROC_FLAG_DONE_MAGIC_POS = 0x4000
PROC_SPELL_TYPE_ALL = 0x7           # also a Riptide whose heal is absorbed
PROC_SPELL_PHASE_HIT = 0x2

mending_tides_heal_228042 = spell(
    id=P.SPELL_MENDING_TIDES_HEAL, name='Mending Tides', school=School.NATURE, attributes=0, cast_time_ms=0,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=kit.RANGE_ANY,
    effects=[Effect(type=EffectType.HEAL, sp_potency=P.HEAL_SP_POTENCY, potency_kind='heal',
                    time_basis_ms=P.TIDES_INTERVAL_S * 1000, implicit_target_a=kit.TARGET_UNIT_TARGET_ALLY)],
    spell_icon_id=P.ICON_TIDES,
    notes='Classless enchants W9, Mending Tide: one wave on one ally, cast by the shaman from the script of 228041. '
          'Shape of Healing Rain\'s pulse 202284: triggered, so it sets off none of the shaman\'s procs, but it crits. '
          'Family 11 without a class bit: no talent percent reaches it.',
    raw_overrides=kit_raw('Heals the target for {pot1}.', instant=True, AttributesEx2=kit.ATTR2_IGNORE_LINE_OF_SIGHT,
                          DefenseType=DEFENSE_MAGIC, SpellClassSet=FAMILY_SHAMAN, SpellLevel=SPELL_LEVEL,
                          SpellVisualID_1=VISUAL_WAVE),
)


def _ally_buff(spell_id: int, name: str, effect: Effect, duration_s: int, icon: int, desc: str, aura_desc: str,
               notes: str, *, attributes_ex5: int = 0, **raw):
    """A visible buff the shaman puts on an ally from any distance, one per shaman, never saved."""
    buff = spell(
        id=spell_id, name=name, school=School.NATURE, attributes=0, cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=kit.RANGE_ANY,
        duration_ms=duration_s * 1000, effects=[effect], spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(desc, aura_desc, instant=True, AttributesEx=kit.ATTR1_NO_THREAT,
                              AttributesEx2=kit.ATTR2_IGNORE_LINE_OF_SIGHT,
                              AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS | ATTR3_DOT_STACKING_RULE,
                              AttributesEx5=attributes_ex5, SpellClassSet=FAMILY_SHAMAN, **raw),
    )
    custom_attr(buff, kit.ATTR0_CU_AURA_CANNOT_BE_SAVED)
    return buff


mending_tides_228041 = _ally_buff(
    P.SPELL_MENDING_TIDES, 'Mending Tides',
    Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DUMMY, amplitude=P.TIDES_INTERVAL_S * 1000,
           implicit_target_a=kit.TARGET_UNIT_TARGET_ALLY),
    P.TIDES_DURATION_S, P.ICON_TIDES,
    f'Heals the target and up to {P.TIDES_ALLIES} injured allies within {P.TIDES_RANGE_YARDS} yards for '
    + pot_text(mending_tides_heal_228042) + ' every $t1 sec for $d.',
    f'Heals you and up to {P.TIDES_ALLIES} injured allies near you every $t1 sec.',
    'Classless enchants W9, Mending Tide: the waves, one ally at a time (LIMIT_N). spell_custom_mending_tides casts '
    'the heal 228042 and Mending Chains 228043. Not hasted: 3 waves. Runs on when Chain Heal consumes the Riptide; '
    'goes with the enchant.',
    attributes_ex5=ATTR5_LIMIT_N,
)
scripted_by(mending_tides_228041, 'spell_custom_mending_tides')

mending_chains_228043 = _ally_buff(
    P.SPELL_MENDING_CHAINS, 'Mending Chains',
    Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_HEALING_RECEIVED, base_points=P.CHAINS_PCT - 1,
           implicit_target_a=kit.TARGET_UNIT_TARGET_ALLY),
    P.CHAINS_DURATION_S, P.ICON,
    "Increases the healing the target takes from the caster's Chain Heal by $s1% for $d.",
    "Healing taken from the caster's Chain Heal increased by $s1%.",
    'Classless enchants W9, Mending Tide: aura 283 on the Chain Heal bit (an empty mask would take every shaman heal); '
    'the engine asks for the same caster.',
    EffectSpellClassMaskA_1=CHAIN_HEAL_D0,
)

mending_tide_228040 = kit.enchant_aura(
    P.SPELL_MENDING_TIDE_AURA, 'Mending Tide',
    P.tides_text(' for ' + pot_text(mending_tides_heal_228042)) + f' {P.CHAINS_TEXT} {P.KEEP_TEXT}', icon=P.ICON,
    ProcTypeMask=PROC_FLAG_DONE_MAGIC_POS, ProcChance=100,
    notes='Classless enchants W9, Mending Tide: the slotted enchant aura (hidden, never saved). Its spell_proc row is '
          'Riptide\'s landed cast; spell_custom_mending_tide starts Mending Tides (clause 1) and grants the Improved '
          'Chain Heal buff 202671 (clause 3).',
)
# attributes 0: a triggered Riptide (Rip Current, Low Tide) does not count.
procs_on(mending_tide_228040, proc_flags=PROC_FLAG_DONE_MAGIC_POS, family_name=FAMILY_SHAMAN,
         family_mask=(0, 0, RIPTIDE_D2), spell_type_mask=PROC_SPELL_TYPE_ALL, spell_phase_mask=PROC_SPELL_PHASE_HIT,
         chance=100)
scripted_by(mending_tide_228040, 'spell_custom_mending_tide')
