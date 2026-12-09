"""
Embrace of the Viper (docs/dungeons/wailing-caverns-rework.md ## Loot, "The set", ruling 65; the gear HANDOFF section
4.2; QUESTIONS G2 B as amended by the user 2026-12-08, G16 A, G17 A): stock ItemSet 162 restated with two new
bonuses. The set keeps its stock name and its stock item list (each piece's first tier, the stock entries, in the
stock order); its four stock bonuses (41740 2 piece Nature spell power, 41739 3 piece expertise, 41644 4 piece spell
power, 41741 5 piece Intellect) leave the set row and the stock spells themselves stay untouched. No new ItemSet id.

  ItemSet  Set                    Pieces (keys; the LIST files declare them as `base=` stock items)
  162      Embrace of the Viper   wc_belt_of_the_fang 10412 (Anacondra), wc_footpads_of_the_fang 10411 (Serpentis),
                                  wc_gloves_of_the_fang 10413 (Cobrahn), wc_leggings_of_the_fang 10410 (Cobrahn),
                                  wc_armor_of_the_fang 6473 (Pythas)

The pieces keep the stock `itemset` 162 on every tier (a `base=` piece copies its stock row), so the server counts a
Normal, a Heroic and an Empowered piece alike (AddItemsSetItem counts by `item_template.itemset`); every tier pays the
0.9 set discount; five different armor slots, so no piece can count twice and none needs a unique flag. Set spells have
no tier copies: one bonus serves every item level and scales with the wearer's attack power.

**Numbers** (G17 A: sized from the Haunted Shadowcraft 3 piece Wraith Venom and the Molten Darkmantle 3 piece Slag
Burst, the Dire Maul G4 C method; the derivation is in the WCG-SETS report). Every tunable number is in the block "Set
bonus numbers" below; lib/test_wailing_caverns_sets.py checks the spell data follows it. No number is a C++ constant:
the 5 piece buff takes its duration from the Bite it follows.

**Proc rules** (docs/Systems.md section 5): a set bonus carries no item, so `Aura::CalcProcChance` multiplies Viper's
Bite's spell_proc chance by Proc Chance; the script never rolls. Viper's Bite rolls once per cast (the Dire Maul
once-per-cast guard in its script). Embrace of the Viper is no proc at all: the Bite's own aura script grants the haste
when the Bite is applied or reapplied to a target (AURA_EFFECT_HANDLE_REAL or REAPPLY), never on its periodic ticks
(user ruling 2026-12-08, G2 B amended). The haste lasts the applied Bite's full duration and is outside every haste
group (no spell_group row: it stacks with Berserking, Rapid Fire and Dark Soul: Misery). Payouts carry
SPELL_ATTR3_SUPPRESS_CASTER_PROCS (it gates the Bite's application hit; its ticks are PROC_FLAG_DONE_PERIODIC events,
which neither bonus listens to). No look was checked in game.

Ids: the `wailing_caverns_items` reservation's SETS slice 218590-218604 (source/ids.yaml):

  218590  Viper's Bite (3)           your landed melee and ranged hits (auto attacks and abilities, hit phase, normal
                                     or critical), one roll per cast, 20% x Proc Chance, 3 s internal cooldown
                                     (spell_wc_set_vipers_bite): 218591 at the hit's target.
  218591  Viper's Bite               Nature damage every 2 s for 6 s, attack power potency 15 a tick, dispel type
                                     Poison (G16 A); one per target per wearer, a new Bite refreshes it
                                     (spell_wc_set_vipers_bite_dot: on its application or reapplication, a wearer
                                     with 218592 gains 218593 for the Bite's duration).
  218592  Embrace of the Viper (5)   a marker the Bite's script reads; no proc.
  218593  Embrace of the Viper       haste +5% (aura 193: melee, ranged and casting speed, so the GCD too), the
                                     applied Bite's duration; refreshed by the next Bite; in no spell group.
  218594-218604                      spare.

Scripts: modules/mod-dungeon-bosses/src/DungeonSets/wailing_caverns_set_bonuses.cpp (ids mirrored in
WailingCavernsSetLogic.h).
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.registry import pot_text, procs_on, scripted_by, spell
from lib.dsl.sets import item_set

# =====================================================================================================================
# Set bonus numbers (G17 A, the Dire Maul G4 C method; derivation in the WCG-SETS report). Change a number here.

# Viper's Bite (3 pieces)
VIPERS_BITE_CHANCE_PCT = 20  # per landed melee or ranged hit (one roll per cast), times Proc Chance
VIPERS_BITE_COOLDOWN_S = 3  # spell_proc internal cooldown
VIPERS_BITE_DURATION_S = 6
VIPERS_BITE_TICK_S = 2
VIPERS_BITE_AP_POTENCY = 15.0  # attack power potency a tick (3 ticks, 45 a full Bite)
# Embrace of the Viper (5 pieces)
EMBRACE_HASTE_PCT = 5  # all haste, outside every haste group (G2 B amended); lasts the applied Bite's duration

# =====================================================================================================================

SET_EMBRACE_OF_THE_VIPER = 162
# The stock ItemSet.dbc 162 item list order (10412, 10411, 10413, 10410, 6473): the row lists each piece's first tier.
SET_PIECES = (
    "wc_belt_of_the_fang",
    "wc_footpads_of_the_fang",
    "wc_gloves_of_the_fang",
    "wc_leggings_of_the_fang",
    "wc_armor_of_the_fang",
)

_TEXT_MASKS = {
    'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '',
    'Description_Lang_Mask': 16712190, 'AuraDescription_Lang_Mask': 16712190,
}

_TARGET_UNIT_CASTER = 1
_TARGET_UNIT_TARGET_ENEMY = 6

_ATTR0_PASSIVE = 0x00000040
_ATTR0_AURA_IS_DEBUFF = 0x04000000
_ATTR3_SUPPRESS_CASTER_PROCS = 0x00010000

_DMG_CLASS_NONE = 0
_DMG_CLASS_MAGIC = 1
_DISPEL_POISON = 4

# spell_proc (SpellMgr.h)
_PROC_FLAG_DONE_MELEE_AUTO_ATTACK = 0x00000004
_PROC_FLAG_DONE_SPELL_MELEE_DMG_CLASS = 0x00000010
_PROC_FLAG_DONE_RANGED_AUTO_ATTACK = 0x00000040
_PROC_FLAG_DONE_SPELL_RANGED_DMG_CLASS = 0x00000100
_PROC_SPELL_TYPE_DAMAGE = 0x1
_PROC_SPELL_PHASE_HIT = 0x2
_PROC_HIT_NORMAL = 0x1
_PROC_HIT_CRITICAL = 0x2

# The wearer's melee and ranged hits: auto attacks and abilities (no periodic ticks: PROC_FLAG_DONE_PERIODIC is out).
WEAPON_HITS_DONE = (_PROC_FLAG_DONE_MELEE_AUTO_ATTACK | _PROC_FLAG_DONE_SPELL_MELEE_DMG_CLASS
                    | _PROC_FLAG_DONE_RANGED_AUTO_ATTACK | _PROC_FLAG_DONE_SPELL_RANGED_DMG_CLASS)

# Stock icons (SpellIcon.dbc, var/spell_icon_names.csv); no SpellVisual: none was checked in game (a designer pick).
_ICON_POISON_STING = 163  # Ability_PoisonSting
_ICON_SERPENT_SWIFTNESS = 2225  # Ability_Hunter_SerpentSwiftness


def _raw(desc: str = '', aura_desc: str = '', spell_level: int = 0, **more) -> dict:
    return {'SpellClassSet': 0, 'EquippedItemClass': -1, 'SpellLevel': spell_level, 'CastingTimeIndex': 1,
            'Description_Lang_enUS': desc, 'AuraDescription_Lang_enUS': aura_desc, **_TEXT_MASKS, **more}


def _bonus(spell_id: int, name: str, desc: str, icon: int, notes: str, *, proc_type_mask: int = 0) -> object:
    """A set bonus: the passive DUMMY aura ItemSet.dbc names (applied by AddItemsSetItem, so no item: Proc Chance
    applies to its spell_proc chance). Its description is the "(N) Set:" line."""
    return spell(
        id=spell_id, name=name, school=School.NORMAL, attributes=_ATTR0_PASSIVE, cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=-1,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, implicit_target_a=_TARGET_UNIT_CASTER)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=_raw(desc, ProcTypeMask=proc_type_mask, ProcChance=100 if proc_type_mask else 0),
    )


# =====================================================================================================================
# Embrace of the Viper (5 pieces): the haste the Bite's application grants

embrace_of_the_viper_haste_218593 = spell(
    id=218593, name='Embrace of the Viper', school=School.NATURE, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=VIPERS_BITE_DURATION_S * 1000,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.HASTE_ALL, base_points=EMBRACE_HASTE_PCT - 1,
                    implicit_target_a=_TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_SERPENT_SWIFTNESS,
    notes='Wailing Caverns set, Embrace of the Viper 5 piece: haste +5% (aura 193, SPELL_AURA_MELEE_SLOW in the core: '
          'melee, ranged and casting speed, so the GCD too; base 4 + die 1), a visible buff on the wearer. Cast by '
          'spell_wc_set_vipers_bite_dot when the wearer\'s Viper\'s Bite 218591 is applied or reapplied to a target; '
          'the script sets its duration to that Bite\'s full duration (never shorter than what is left), and nothing '
          'else ever extends it. In no spell group (user ruling 2026-12-08, G2 B amended): it stacks with Berserking, '
          'Rapid Fire and Dark Soul: Misery. A percent, the same at every item level (set spells have no tier copies).',
    raw_overrides=_raw('Haste increased by $s1%.', 'Haste increased by $s1%.', DefenseType=_DMG_CLASS_NONE,
                       AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS),
)

embrace_of_the_viper_218592 = _bonus(
    218592, 'Embrace of the Viper',
    'When you apply Viper\'s Bite to a target, your haste is increased by $218593s1% for the Bite\'s duration.',
    _ICON_SERPENT_SWIFTNESS,
    'Wailing Caverns set, Embrace of the Viper 5 piece: a marker, no proc (no ProcTypeMask, no spell_proc row). '
    'spell_wc_set_vipers_bite_dot reads it on the Bite\'s application or reapplication (never on a tick) and casts '
    '218593 on the wearer.',
)

# =====================================================================================================================
# Viper's Bite (3 pieces)

vipers_bite_dot_218591 = spell(
    id=218591, name='Viper\'s Bite', school=School.NATURE, dispel=_DISPEL_POISON,
    attributes=_ATTR0_AURA_IS_DEBUFF, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=100.0, duration_ms=VIPERS_BITE_DURATION_S * 1000,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DAMAGE,
                    amplitude=VIPERS_BITE_TICK_S * 1000, ap_potency=VIPERS_BITE_AP_POTENCY,
                    potency_kind='periodic', implicit_target_a=_TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=_ICON_POISON_STING,
    notes='Wailing Caverns set, Viper\'s Bite 3 piece: the envenom (ruling 65). Nature damage every 2 s for 6 s, '
          'attack power potency 15 a tick (time basis = the tick, the Wraith Venom shape), DefenseType MAGIC. Dispel '
          'type Poison (G16 A: a cleanse removes it); SpellClassSet 0, so it is no rogue poison '
          '(Rogue::IsRoguePoisonDamage needs the rogue family) and no bleed: Shadowcraft\'s Wraith Venom and Grave Rot '
          'never count its ticks. One per target per wearer: a new Bite refreshes it, never stacks. '
          'spell_wc_set_vipers_bite_dot grants Embrace of the Viper 218593 to a 5 piece wearer on the application or '
          'reapplication only.',
    raw_overrides=_raw('Deals {pot1} Nature damage every $t1 sec for $d.', 'Taking Nature damage every $t1 sec.',
                       spell_level=1, DefenseType=_DMG_CLASS_MAGIC, AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS),
)
scripted_by(vipers_bite_dot_218591, 'spell_wc_set_vipers_bite_dot')

vipers_bite_218590 = _bonus(
    218590, 'Viper\'s Bite',
    'Your melee and ranged hits have a chance to envenom the target with Viper\'s Bite, dealing '
    + pot_text(vipers_bite_dot_218591, variant='total')
    + f' Nature damage over $218591d. This effect cannot occur more than once every {VIPERS_BITE_COOLDOWN_S} sec.',
    _ICON_POISON_STING,
    'Wailing Caverns set, Viper\'s Bite 3 piece (ruling 65). spell_proc: the wearer\'s melee and ranged auto attacks '
    'and abilities (no periodic ticks), damage, hit phase, normal or critical hits, 20% (times Proc Chance: a set '
    'bonus), 3 s internal cooldown; spell_wc_set_vipers_bite accepts one event per cast (the hit on the cast\'s own '
    'target, or a cast\'s first hit when it has none) on a living, attackable target and casts 218591 at it.',
    proc_type_mask=WEAPON_HITS_DONE,
)
procs_on(vipers_bite_218590, proc_flags=WEAPON_HITS_DONE, spell_type_mask=_PROC_SPELL_TYPE_DAMAGE,
         spell_phase_mask=_PROC_SPELL_PHASE_HIT, hit_mask=_PROC_HIT_NORMAL | _PROC_HIT_CRITICAL,
         chance=float(VIPERS_BITE_CHANCE_PCT), cooldown_ms=VIPERS_BITE_COOLDOWN_S * 1000)
scripted_by(vipers_bite_218590, 'spell_wc_set_vipers_bite')

# =====================================================================================================================
# The set: stock ItemSet 162 restated (stock name and item list kept, stock bonuses replaced; no new ItemSet id)

SET_BONUSES = ((3, vipers_bite_218590), (5, embrace_of_the_viper_218592))

item_set(SET_EMBRACE_OF_THE_VIPER, items=SET_PIECES, bonuses=SET_BONUSES)
