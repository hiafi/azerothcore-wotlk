"""
Classless enchants W3, Demonic Persistence: the spells
(`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md` section 5, Demonic Persistence). Ids, numbers and
definitions: `lib/mystic_enchants_w3/demonic_persistence.py`. Shared pieces: `lib/mystic_enchants_kit.py`. Scripts:
`src/server/scripts/Custom/custom_enchant_demonic_persistence.cpp`.

- 226860: the hidden aura of the slotted enchant, and the sacrifice's proc: a family-0 row on every direct spell hit;
  spell_custom_demonic_persistence_aura keeps Incinerate and Mind Blast (OriginalOf).
- 226861 the sacrifice's Fire hit on the target: 40 potency, family 0, triggered, suppresses caster procs.
- 226862 the main demon's buff: 5% more damage, up to 4 stacks, 15 sec, refreshed by each sacrifice.
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import kit_raw
from lib.dsl.registry import custom_attr, pot_text, procs_on, scripted_by, spell
from lib.mystic_enchants_w3 import demonic_persistence as P

PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG = 0x10000     # direct hits only; DoT ticks are 0x40000
PROC_SPELL_TYPE_DAMAGE = 1
PROC_SPELL_PHASE_HIT = 2
TARGET_UNIT_TARGET_ENEMY = 6
TARGET_UNIT_PET = 5
RANGE_ANY = 50000.0             # script-cast on a unit: a spell without a range gets almost none
SCHOOL_MASK_ALL = 127
SPELL_LEVEL_HAND_OF_GULDAN = 10      # Hand of Gul'dan's
VISUAL_SEARING_PAIN = 945       # Searing Pain 5676: a burst of fire on the target

sacrifice_226861 = spell(
    id=P.SPELL_DEMONIC_SACRIFICE, name='Demonic Persistence', school=School.FIRE, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_ANY,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, sp_potency=P.SACRIFICE_POTENCY, potency_kind='direct',
                    implicit_target_a=TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=P.ICON_SACRIFICE,
    notes='Classless enchants W3, Demonic Persistence: the sacrificed Wild Imp\'s Fire hit, cast by the warlock on '
          f'the Incinerate or Mind Blast target. {P.SACRIFICE_POTENCY:g} potency [start]. Class set 0, triggered, '
          'SUPPRESS_CASTER_PROCS: no Warlock modifier, Hot Streak, Backdraft or engine sees it. Not an added spell.',
    raw_overrides=kit_raw(
        'A sacrificed Wild Imp deals {pot1} Fire damage to the target.', instant=True,
        AttributesEx=kit.ATTR1_NO_THREAT, AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS, DefenseType=1,
        ProcChance=101, SpellLevel=SPELL_LEVEL_HAND_OF_GULDAN, SpellVisualID_1=VISUAL_SEARING_PAIN),
)

demon_buff_226862 = spell(
    id=P.SPELL_DEMONIC_PERSISTENCE_BUFF, name='Demonic Persistence', school=School.SHADOW, cast_time_ms=0,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_ANY,
    duration_ms=P.BUFF_DURATION_S * 1000,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_DONE,
                    base_points=P.DEMON_DAMAGE_PCT_PER_STACK - 1, misc_value=SCHOOL_MASK_ALL,
                    implicit_target_a=TARGET_UNIT_PET)],
    spell_icon_id=P.ICON_BUFF,
    notes='Classless enchants W3, Demonic Persistence: the main demon\'s buff, added by the warlock (AddAura) at each '
          f'sacrifice: {P.DEMON_DAMAGE_PCT_PER_STACK}% more damage per stack, up to {P.MAX_STACKS}, '
          f'{P.BUFF_DURATION_S} sec, refreshed by each sacrifice [start]. Never on a Wild Imp. Not saved, and the '
          'enchant aura\'s removal takes it from the demon.',
    raw_overrides=kit_raw(
        'Increases the demon\'s damage.', 'Damage increased by $s1%.', instant=True,
        AttributesEx=kit.ATTR1_NO_THREAT, AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS,
        CumulativeAura=P.MAX_STACKS),
)
custom_attr(demon_buff_226862, kit.ATTR0_CU_AURA_CANNOT_BE_SAVED)

demonic_persistence_226860 = kit.enchant_aura(
    P.SPELL_DEMONIC_PERSISTENCE_AURA, 'Demonic Persistence',
    f'{P.CLAUSE_CUT_TEXT} Incinerate and Mind Blast sacrifice your Wild Imp with the fewest casts left. It deals '
    f'{pot_text(sacrifice_226861, variant="avg")} Fire damage to the target, can trigger Molten Core as an Implosion '
    f'does, and makes your demon deal ${P.SPELL_DEMONIC_PERSISTENCE_BUFF}s1% more damage for '
    f'${P.SPELL_DEMONIC_PERSISTENCE_BUFF}d, stacking up to {P.MAX_STACKS} times.',
    icon=P.ICON_SACRIFICE, school=School.FIRE,
    notes='Classless enchants W3, Demonic Persistence: the slotted enchant aura (hidden, never saved). Its proc row '
          'is every direct spell hit; spell_custom_demonic_persistence_aura keeps Incinerate and Mind Blast '
          '(OriginalOf) for the sacrifice. Its removal takes the buff from the demon. The imp crits are seen by '
          'the UnitScript custom_enchant_demonic_persistence_imp_crit.',
    ProcTypeMask=PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG, ProcChance=100,
)
# Family 0 and no school: Incinerate (Warlock) and Mind Blast (Priest) and any twin of them, whatever its family, reach
# CheckProc, which keeps the two by OriginalOf. Phase HIT: a miss sacrifices nothing. Triggered casts never proc (no
# TRIGGERED_CAN_PROC), so the sacrifice's own hit and any copy are left out.
procs_on(demonic_persistence_226860, PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG, spell_type_mask=PROC_SPELL_TYPE_DAMAGE,
         spell_phase_mask=PROC_SPELL_PHASE_HIT, chance=100)
scripted_by(demonic_persistence_226860, 'spell_custom_demonic_persistence_aura')
