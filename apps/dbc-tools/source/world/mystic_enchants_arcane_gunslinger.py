"""
Classless enchants W5, Arcane Gunslinger: the spells
(`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md` section 4 batch 5, Arcane Gunslinger). Ids,
numbers and definitions: `lib/mystic_enchants_w5/arcane_gunslinger.py`. Shared pieces: `lib/mystic_enchants_kit.py`.
Scripts: `src/server/scripts/Custom/custom_enchant_arcane_gunslinger.cpp`.

- 227210: the hidden aura of the slotted enchant. Its `spell_proc` row (family 0 plus a C++ check) is every landed
  ranged auto attack and ranged-class spell hit of the player, triggered ones too: Auto Shot 75 (never the Wild Quiver
  shot 53254, which shares its bit) and Arcane Shot (3044, its twins through OriginalOf, and Improved Aimed Shot's free
  201933) grant a Gunslinger stack (clause 1). Its removal takes Gunslinger away.
- 227211 Arcane Bullet (taught, hunter tab Marksmanship): an instant shot for 150% ranged weapon damage as Arcane
  (decision 2: a shot in another school is weapon damage), 12 sec, no category (its own cooldown, not Arcane Shot's
  1173), 5% base mana. A hunter shot: family 9 on d0 b29 alone (WP1's bit, in HUNTER_SHOTS, so Mortal Shots and Ranged
  Weapon Specialization reach it), the ranged slot and EquippedItemClass 2 (bow, gun, crossbow; ranged attack power),
  35 yd. Cast only while clause 2 is usable.
- 227212 Gunslinger: up to 5 stacks, 15 sec, not saved. +4% damage per stack on Arcane Shot (d0 0x800) and Arcane
  Bullet (d0 b29), family 9. Arcane Barrage is family 3, so its +4% per stack is spell_custom_arcane_gunslinger_barrage
  on 44425. Gaining Missile Barrage (44401, any source) removes it: spell_custom_arcane_gunslinger_missile_barrage.
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School, SpellModOp
from lib.dsl.dungeon_kit import kit_raw
from lib.dsl.registry import custom_attr, procs_on, scripted_by, spell
from lib.mystic_enchants_w5 import arcane_gunslinger as P

FAMILY_HUNTER = 9
TARGET_UNIT_TARGET_ENEMY = 6
DMG_CLASS_RANGED = 3
PREVENTION_PACIFY = 2
ATTR0_SHOT = 0x10002                    # USES_RANGED_SLOT | 0x10000: Arcane Shot's / Aimed Shot's shot attributes
ATTR2_DO_NOT_RESET_COMBAT_TIMERS = 0x20000  # the stock shot flag (Arcane / Aimed / Chimera Shot)
WEAPON_CLASS = 2
RANGED_WEAPONS = 262156                 # bow, gun, crossbow (the stock shots')
CASTING_TIME_RANGED_INSTANT = 18        # -1,000,000 ms: instant despite the ranged slot's +500 ms
RANGE_INDEX_RANGED = 114                # SPELL_RANGE_RANGED, Arcane Shot's and Auto Shot's
RANGED_RANGE = 35.0
SHOT_SPEED = 40.0
GCD_CATEGORY = 133
GCD_MS = 1500
VISUAL_ARCANE_SHOT = 3299               # Arcane Shot 3044's

PROC_FLAG_DONE_RANGED_AUTO_ATTACK = 0x40
PROC_FLAG_DONE_SPELL_RANGED_DMG_CLASS = 0x100
PROC_SPELL_TYPE_DAMAGE = 0x1
PROC_SPELL_PHASE_HIT = 0x2
PROC_HIT_NORMAL = 0x1
PROC_HIT_CRITICAL = 0x2
PROC_ATTR_TRIGGERED_CAN_PROC = 0x2
GUNSLINGER_PROC_FLAGS = PROC_FLAG_DONE_RANGED_AUTO_ATTACK | PROC_FLAG_DONE_SPELL_RANGED_DMG_CLASS

arcane_bullet_227211 = spell(
    id=P.SPELL_ARCANE_BULLET, name='Arcane Bullet', school=School.ARCANE, attributes=ATTR0_SHOT, cast_time_ms=0,
    cooldown_ms=P.BULLET_COOLDOWN_S * 1000, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=P.BULLET_MANA_PCT,
    range_yards=RANGED_RANGE,
    effects=[
        # Viper's Mark's pair: the 0 point normalized effect makes the weapon part normalized.
        Effect(type=EffectType.NORMALIZED_WEAPON_DMG, base_points=-1, implicit_target_a=TARGET_UNIT_TARGET_ENEMY),
        Effect(type=EffectType.WEAPON_PERCENT_DAMAGE, weapon_potency=float(P.BULLET_WEAPON_PCT),
               implicit_target_a=TARGET_UNIT_TARGET_ENEMY),
    ],
    spell_icon_id=P.ICON_ARCANE_BULLET,
    notes='Classless enchants W5, Arcane Gunslinger: taught while the enchant is on (hunter tab Marksmanship); cast '
          'only while clause 2 is usable (spell_custom_arcane_gunslinger_bullet). An instant shot, 150% ranged weapon '
          'damage as Arcane, 12 sec with no category (not Arcane Shot\'s 1173), 5% base mana (Arcane Shot\'s cost). '
          'The stock shot frame (Arcane Shot\'s): ranged slot, EquippedItemClass 2 / 262156, DmgClass RANGED, 35 yd, '
          'Speed 40, GCD 133/1500, Auto Shot resumes. Family 9 on d0 b29 alone (Arcane Bullet, W5 WP1).',
    raw_overrides=kit_raw(
        f'A shot that deals $s2% weapon damage as Arcane damage. {P.WEAPONS_TEXT}',
        AttributesEx2=ATTR2_DO_NOT_RESET_COMBAT_TIMERS, CastingTimeIndex=CASTING_TIME_RANGED_INSTANT,
        DefenseType=DMG_CLASS_RANGED, EquippedItemClass=WEAPON_CLASS, EquippedItemSubclass=RANGED_WEAPONS,
        FacingCasterFlags=1, ModalNextSpell=P.AUTO_SHOT, PreventionType=PREVENTION_PACIFY, ProcChance=101,
        RangeIndex=RANGE_INDEX_RANGED, Speed=SHOT_SPEED, SpellClassSet=FAMILY_HUNTER,
        SpellClassMask_1=P.ARCANE_BULLET_D0, SpellLevel=P.SPELL_LEVEL_ARCANE_SHOT, SpellVisualID_1=VISUAL_ARCANE_SHOT,
        StartRecoveryCategory=GCD_CATEGORY, StartRecoveryTime=GCD_MS),
)
scripted_by(arcane_bullet_227211, 'spell_custom_arcane_gunslinger_bullet')

gunslinger_227212 = spell(
    id=P.SPELL_GUNSLINGER, name='Gunslinger', school=School.ARCANE, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=P.GUNSLINGER_DURATION_S * 1000,
    effects=[kit.self_aura(AuraType.ADD_PCT_MODIFIER, P.GUNSLINGER_PCT, misc_value=int(SpellModOp.DAMAGE))],
    spell_icon_id=P.ICON_GUNSLINGER,
    notes='Classless enchants W5, Arcane Gunslinger: clause 1\'s stacks, up to 5 (CumulativeAura), 15 sec, each new '
          'stack refreshes them. SPELLMOD_DAMAGE +4% per stack on family 9 d0 0x800 | 0x20000000: Arcane Shot 3044 '
          'and its free echo 201933 (and the NPC Arcane Shots and Beast Lore tame quest spells, which a player never '
          'casts) and Arcane Bullet 227211. Arcane Barrage (family 3) gets its share from a script. Not saved, and '
          'removed with the enchant aura and by gaining Missile Barrage.',
    raw_overrides=kit_raw(
        'Increases the damage of Arcane Shot, Arcane Barrage and Arcane Bullet.',
        'Arcane Shot, Arcane Barrage and Arcane Bullet deal $s1% more damage per stack.', instant=True,
        AttributesEx=kit.ATTR1_NO_THREAT, AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS,
        CumulativeAura=P.GUNSLINGER_MAX, SpellClassSet=FAMILY_HUNTER,
        EffectSpellClassMaskA_1=P.ARCANE_SHOT_D0 | P.ARCANE_BULLET_D0),
)
custom_attr(gunslinger_227212, kit.ATTR0_CU_AURA_CANNOT_BE_SAVED)

kit.taught_spell_rows(P.ADDED_SPELLS[0], P.LINE_HUNTER_MARKSMANSHIP)

arcane_gunslinger_227210 = kit.enchant_aura(
    P.SPELL_ARCANE_GUNSLINGER_AURA, 'Arcane Gunslinger',
    f'Your Auto Shot and Arcane Shot hits grant Gunslinger, stacking up to {P.GUNSLINGER_MAX} times for '
    f'${P.SPELL_GUNSLINGER}d. Each stack increases the damage of Arcane Shot, Arcane Barrage and Arcane Bullet by '
    f'${P.SPELL_GUNSLINGER}s1%. Gaining Missile Barrage removes them. You learn Arcane Bullet: an instant shot for '
    f'${P.SPELL_ARCANE_BULLET}s2% weapon damage as Arcane, {P.BULLET_COOLDOWN_S} sec cooldown. {P.WEAPONS_TEXT}',
    icon=P.ICON, school=School.ARCANE,
    notes='Classless enchants W5, Arcane Gunslinger: the slotted enchant aura (hidden, never saved). Its spell_proc '
          'row is every landed ranged auto attack and ranged-class spell hit; spell_custom_arcane_gunslinger_enchant '
          'keeps the player\'s own Auto Shot 75 and Arcane Shot hits (OriginalOf 3044, and 201933) while clause 1 is '
          'active and grants a Gunslinger stack. Its removal takes Gunslinger away.',
    ProcTypeMask=GUNSLINGER_PROC_FLAGS, ProcChance=100,
)
# Family 0 plus the C++ check, which keys on spell ids (a twin of Arcane Shot may be family 0): damage, phase HIT,
# normal and critical hits, triggered casts too (the free Arcane Shot 201933 is cast triggered).
procs_on(arcane_gunslinger_227210, GUNSLINGER_PROC_FLAGS, spell_type_mask=PROC_SPELL_TYPE_DAMAGE,
         spell_phase_mask=PROC_SPELL_PHASE_HIT, hit_mask=PROC_HIT_NORMAL | PROC_HIT_CRITICAL,
         attributes_mask=PROC_ATTR_TRIGGERED_CAN_PROC, chance=100)
scripted_by(arcane_gunslinger_227210, 'spell_custom_arcane_gunslinger_enchant')

# Second bindings beside spell_mage_arcane_barrage (44425) and spell_mage_missile_barrage_proc (44401).
scripted_by(P.ARCANE_BARRAGE, 'spell_custom_arcane_gunslinger_barrage')
scripted_by(P.MISSILE_BARRAGE, 'spell_custom_arcane_gunslinger_missile_barrage')
