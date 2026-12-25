"""
Classless enchants W1, Gathering Dread (the Haunt amplifier; working name): the spells
(`.agents/plans/classless-fusions/classless-fusions.AMPLIFIERS.md` section 3, row 5). Ids, numbers and definitions:
`lib/mystic_enchants_w1/amp_haunt.py`. Shared pieces: `lib/mystic_enchants_kit.py`. Scripts:
`src/server/scripts/Custom/custom_enchant_amp_haunt.cpp`.

- 226940: the hidden aura of the slotted enchant. Its `spell_proc` row fires on every periodic damage tick the player
  deals; the script keeps the ticks on a target that holds the player's Haunt.
- 226941: the store, a hidden aura on the caster. Haunt is a single-target aura, so a caster has one Haunt and one
  store. Its amount is the damage stored; not saved, gone on death and with the enchant.
- 226942 Gathering Dread: the release, set by the script to 15% of the store and nothing else (no crit, no partial
  resist, no caster or target modifier, never a proc).
- Haunt 48181 gets a script pair: the release when Haunt ends, and the stale-store check when it is cast.
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import kit_raw
from lib.dsl.registry import custom_attr, procs_on, scripted_by, spell
from lib.mystic_enchants_w1 import amp_haunt as P

PROC_FLAG_DONE_PERIODIC = 0x40000
PROC_SPELL_TYPE_DAMAGE = 0x1
PROC_SPELL_PHASE_HIT = 0x2
TARGET_UNIT_TARGET_ENEMY = 6
RANGE_ANY = 50000.0                 # script-cast on a unit: a spell without a range gets almost none
SPELL_LEVEL_HAUNT = 60

ATTR0_HIDDEN = kit.ATTR0_DO_NOT_DISPLAY
ATTR2_CANT_CRIT = 0x20000000
ATTR3_ALWAYS_HIT = 0x00040000
ATTR3_IGNORE_CASTER_MODIFIERS = 0x20000000
ATTR4_NO_CAST_LOG = 0x1             # no partial resist (Unit::CalcAbsorbResist)

amp_haunt_226940 = kit.enchant_aura(
    P.SPELL_AMP_HAUNT_AURA, 'Gathering Dread', P.TEXT, icon=P.ICON,
    notes='Classless enchants W1, Gathering Dread: the slotted enchant aura (hidden, never saved). It procs on each '
          'periodic damage tick the player deals; spell_enchant_amp_haunt_aura keeps the ticks on its Haunt target '
          'and removes the store with the enchant.',
    ProcTypeMask=PROC_FLAG_DONE_PERIODIC, ProcChance=100,
)
# Family 0: every periodic damage tick of the player, any class's DoT. The script keeps only a living target with the
# player's Haunt. A tick that was fully absorbed has no hit bit, so it never procs (and would store 0).
procs_on(amp_haunt_226940, PROC_FLAG_DONE_PERIODIC, spell_type_mask=PROC_SPELL_TYPE_DAMAGE,
         spell_phase_mask=PROC_SPELL_PHASE_HIT, chance=100)
scripted_by(amp_haunt_226940, 'spell_enchant_amp_haunt_aura')

amp_haunt_store_226941 = spell(
    id=P.SPELL_AMP_HAUNT_STORE, name='Gathering Dread', school=School.SHADOW, attributes=ATTR0_HIDDEN, cast_time_ms=0,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=-1,
    effects=[kit.self_aura(AuraType.DUMMY, 0)], spell_icon_id=P.ICON,
    notes='Classless enchants W1, Gathering Dread: the store, hidden, on the caster. The amount is the periodic damage '
          'dealt to the haunted target since Haunt was applied (15% of it is released). Not saved; death removes it '
          '(no ALLOW_AURA_WHILE_DEAD), and so do the enchant aura and every end of Haunt.',
    raw_overrides=kit_raw('', '', instant=True, DurationIndex=kit.DURATION_INFINITE, AttributesEx=kit.ATTR1_NO_THREAT,
                          AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS),
)
custom_attr(amp_haunt_store_226941, kit.ATTR0_CU_AURA_CANNOT_BE_SAVED)

amp_haunt_release_226942 = spell(
    id=P.SPELL_AMP_HAUNT_RELEASE, name='Gathering Dread', school=School.SHADOW, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_ANY,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_points=0, die_sides=0,
                    implicit_target_a=TARGET_UNIT_TARGET_ENEMY,
                    potency_excluded='percent-of-other-damage: the script sets the hit to 15% of the periodic damage '
                    'stored while Haunt was up, which already carries every bonus.')],
    spell_icon_id=P.ICON,
    notes='Classless enchants W1, Gathering Dread: the release, cast by spell_enchant_amp_haunt when Haunt expires, is '
          'dispelled or is cast again. Base points 0 with die sides 0: the cast value is the damage, and '
          'spell_enchant_amp_haunt_release sets the hit to it, after the caster and target modifiers. CANT_CRIT, '
          'NO_CAST_LOG (no partial resist), ALWAYS_HIT, IGNORE_CASTER_MODIFIERS, SUPPRESS_CASTER_PROCS. Class set 0.',
    raw_overrides=kit_raw(
        'Releases the damage Gathering Dread stored as Shadow damage.', '', instant=True, DefenseType=1,
        ProcChance=101, SpellLevel=SPELL_LEVEL_HAUNT, SpellVisualID_1=P.VISUAL_RELEASE,
        AttributesEx2=ATTR2_CANT_CRIT,
        AttributesEx3=ATTR3_ALWAYS_HIT | ATTR3_IGNORE_CASTER_MODIFIERS | kit.ATTR3_SUPPRESS_CASTER_PROCS,
        AttributesEx4=ATTR4_NO_CAST_LOG),
)
scripted_by(amp_haunt_release_226942, 'spell_enchant_amp_haunt_release')

scripted_by(P.HAUNT, 'spell_enchant_amp_haunt')
