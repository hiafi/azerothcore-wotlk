"""
Classless enchants W1, Burning Darkness: the spells
(`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md` section 5). Ids, numbers and definitions:
`lib/mystic_enchants_w1/burning_darkness.py`. Shared pieces: `lib/mystic_enchants_kit.py`. Scripts:
`src/server/scripts/Custom/custom_enchant_burning_darkness.cpp`.

- 226560: the hidden aura of the slotted enchant. Its `spell_proc` row is every periodic critical strike (class set 0);
  the script accepts Corruption and Unstable Affliction (through `OriginalOf`) and adds the stacks. Its removal takes
  the stacks away and cuts a lengthened Pyroclasm back.
- 226561: clause 1's hidden aura, a flat duration modifier on the Shadowflame damage over time's class bit.
- 226562 and 226563: the visible stacks for the next Shadowburn and the next Conflagrate.

Pyroclasm's buffs (18093, 63243, 63244) have class set 0 and no class bit, so no spell modifier reaches them: the
5 sec are an `AllSpellScript::OnCalcMaxDuration` in the script file, as are the Shadow Bolt and Unstable Affliction
bonus during Pyroclasm.
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import RANGE_SELF, AuraType, School, SpellModOp
from lib.dsl.dungeon_kit import kit_raw
from lib.dsl.registry import custom_attr, procs_on, scripted_by, spell
from lib.mystic_enchants_w1 import burning_darkness as P

FAMILY_WARLOCK = 5
SHADOWFLAME_DOT_MASK_3 = 0x2    # SpellClassMask_3 (the third word): 47960 and its old rank 61291 only
PROC_FLAG_DONE_PERIODIC = 0x40000
PROC_SPELL_TYPE_DAMAGE = 1
PROC_SPELL_PHASE_HIT = 2
PROC_HIT_CRITICAL = 0x2

burning_darkness_226560 = kit.enchant_aura(
    P.SPELL_BURNING_DARKNESS_AURA, 'Burning Darkness', ' '.join((
        P.SHADOWFLAME_TEXT, P.PYROCLASM_TEXT, P.PYROCLASM_BONUS_TEXT,
        f'Your Corruption and Unstable Affliction critical strikes make your next Shadowburn and your next '
        f'Conflagrate each deal {P.STACK_PCT}% more damage for {P.STACK_DURATION_S} sec, stacking up to '
        f'{P.MAX_STACKS} times.')),
    icon=P.ICON_BURNING_DARKNESS, school=School.SHADOW,
    notes='Classless enchants W1, Burning Darkness: the slotted enchant aura (hidden, never saved). Procs on every '
          'periodic critical strike; spell_enchant_burning_darkness_aura accepts Corruption and Unstable Affliction '
          'and adds the stacks of clauses 4 and 5. Its removal takes the stacks away and cuts Pyroclasm back.',
    ProcTypeMask=PROC_FLAG_DONE_PERIODIC, ProcChance=100,
)
# Class set 0, so another class's taught copy of Corruption or Unstable Affliction would pass the row; the script checks
# the spell.
procs_on(burning_darkness_226560, PROC_FLAG_DONE_PERIODIC, spell_type_mask=PROC_SPELL_TYPE_DAMAGE,
         spell_phase_mask=PROC_SPELL_PHASE_HIT, hit_mask=PROC_HIT_CRITICAL, chance=100)
scripted_by(burning_darkness_226560, 'spell_enchant_burning_darkness_aura')

burning_darkness_shadowflame_226561 = kit.enchant_aura(
    P.SPELL_BURNING_DARKNESS_SHADOWFLAME, 'Burning Darkness', P.SHADOWFLAME_TEXT, icon=P.ICON_BURNING_DARKNESS,
    school=School.SHADOW,
    effects=[kit.self_aura(AuraType.ADD_FLAT_MODIFIER, P.SHADOWFLAME_EXTRA_MS, misc_value=SpellModOp.DURATION)],
    notes='Classless enchants W1, Burning Darkness: clause 1\'s hidden aura. ADD_FLAT_MODIFIER DURATION +6000 ms on '
          'the third class word 0x2: Shadowflame\'s damage over time 47960 (and the unused old rank 61291), not the '
          'cast 47897. 8 sec becomes 14 sec, 4 ticks become 7. Spell modifiers reach only the player\'s own casts.',
    SpellClassSet=FAMILY_WARLOCK, EffectSpellClassMaskA_3=SHADOWFLAME_DOT_MASK_3,
)


def _stacks(spell_id: int, spender: str, icon: int):
    buff = spell(
        id=spell_id, name='Burning Darkness', school=School.SHADOW, cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
        duration_ms=P.STACK_DURATION_S * 1000, effects=[kit.self_aura(AuraType.DUMMY, P.STACK_PCT)],
        spell_icon_id=icon,
        notes=f'Classless enchants W1, Burning Darkness: the stacks for the next {spender}, one per critical strike of '
              f'Corruption or Unstable Affliction. EFFECT_0 is the percent per stack, for the tooltip; the server '
              f'reads EnchantBurningDarkness.h. Spent by the next {spender} hit. Not saved, and removed with the '
              f'enchant aura.',
        raw_overrides=kit_raw(
            f'Your next {spender} deals more damage.',
            f'Your next {spender} deals $s1% more damage per stack.', instant=True,
            AttributesEx=kit.ATTR1_NO_THREAT, AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS,
            CumulativeAura=P.MAX_STACKS),
    )
    custom_attr(buff, kit.ATTR0_CU_AURA_CANNOT_BE_SAVED)
    return buff


burning_darkness_shadowburn_226562 = _stacks(P.SPELL_BURNING_DARKNESS_SHADOWBURN, 'Shadowburn', P.ICON_SHADOWBURN)
burning_darkness_conflagrate_226563 = _stacks(P.SPELL_BURNING_DARKNESS_CONFLAGRATE, 'Conflagrate',
                                              P.ICON_CONFLAGRATE)

scripted_by(P.SHADOW_BOLT, 'spell_enchant_burning_darkness_shadow_bolt')
scripted_by(P.SHADOWBURN, 'spell_enchant_burning_darkness_shadowburn')
