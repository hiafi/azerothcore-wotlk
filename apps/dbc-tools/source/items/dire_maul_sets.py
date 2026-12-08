"""
The Dire Maul jewelry sets (docs/dungeons/dire-maul-rework.md ## Loot, "Jewelry sets", rulings 117 and 123; the
gear HANDOFF section 4.2): four sets of two stock pieces, one per role, each split across two wings. One bonus at 2
pieces, a role effect that scales with the wearer (maximum health, maximum mana, attack power, a percent of spell
haste), never a share of the wearer's damage and never item level (set spells have no tier copies).

  ItemSet  Set (role)                         Pieces (keys; the LIST files pass itemset=)
  1014     Eye of the Demon (tank)            dmaul_ring_of_demonic_potency (Alzzin), dmaul_evil_eye_pendant
                                              (Immol'thar)
  1015     Emerald Tempest (healer)           dmaul_tempest_talisman (Hydrospawn), dmaul_emerald_flame_ring (the
                                              Prince)
  1016     Elder Magus's Guile (caster)       dmaul_ring_of_demonic_guile (Alzzin), dmaul_elder_magus_pendant
                                              (Kalendris)
  1017     Vigor of the Ogre King (physical)  dmaul_band_of_vigor (Lethtendris), dmaul_band_of_the_ogre_king (King
                                              Gordok)

The pieces are stock `base=` items on the boss lists (no tokens, no vendors); every tier carries the set's itemset
and pays the 0.9 set discount; the five set rings are unique-equipped across their tiers (G3 A, user 2026-12-07), so
one ring worn twice (or two of its tiers) never completes a set: the three ring + neck sets need their neck, and
Vigor of the Ogre King needs both bands.

**Numbers** (G4 C, user 2026-12-07: each sized from the Haunted and Molten 3 piece bonuses of the same role; the
derivation is in the DMG-SETS report). Every tunable number is in the block "Set bonus numbers" below, mirrored in
modules/mod-dungeon-bosses/src/DungeonSets/DireMaulSetLogic.h where a script reads it (lib/test_dire_maul_sets.py
checks they agree), so a different ruling is a one-line change here (plus the header line for a script number).

**Proc rules** (docs/Systems.md section 5): set bonuses carry no item, so `Aura::CalcProcChance` multiplies a
spell_proc chance by Proc Chance (Elder Magus's Guile and Vigor of the Ogre King); Eye of the Demon and Emerald
Tempest are health lines, not chances (100%). Elder Magus's Guile and Vigor of the Ogre King roll once per cast (the
Molten once-per-cast guard in their scripts: a hit on a cast's own target, or the first hit of a cast with none).
Payouts carry SPELL_ATTR3_SUPPRESS_CASTER_PROCS, so no payout feeds another proc. Proc payouts are off-GCD (potency
time basis 1.5 s). No look was checked in game.

Ids: the `dire_maul_items` reservation's SETS slice 217070-217089 (source/ids.yaml), five per set:

  Eye of the Demon (1014), tank
  217070  Eye of the Demon (2)        a hit that takes you from 35% health or more to below 35% (spell_proc taken
                                      damage, 100%; spell_dmaul_set_eye_of_the_demon), not while 217072 is on you:
                                      217071 and 217072 on you.
  217071  Eye of the Demon            absorb, 10 s, all schools: 10% of maximum health
                                      (spell_dmaul_set_eye_of_the_demon_shield sets the amount).
  217072  Closed Eye                  the visible 60 s lockout debuff (kept through death, not dispellable).
  Emerald Tempest (1015), healer
  217075  Emerald Tempest (2)         your heal (direct, hit phase, or a heal over time tick) on a player below 35%
                                      health before it lands, you included (spell_dmaul_set_emerald_tempest): 217076;
                                      15 s internal cooldown (spell_proc, started only on a pass).
  217076  Emerald Tempest             restores 2% of your maximum mana (ENERGIZE_PCT).
  Elder Magus's Guile (1016), caster
  217080  Elder Magus's Guile (2)     your spell critical strikes (damage or heal, hit phase; no periodic ticks), one
                                      roll per cast, 50% x Proc Chance (spell_dmaul_set_elder_magus_guile): 217081.
  217081  Elder Magus's Guile         spell haste +10% (MOD_CASTING_SPEED_NOT_STACK: the exclusive spell haste group,
                                      G10 A), 10 s; a new proc refreshes it.
  Vigor of the Ogre King (1017), physical
  217085  Vigor of the Ogre King (2)  your landed melee and ranged hits (auto attacks and abilities), one roll per
                                      cast, 10% x Proc Chance, 3 s internal cooldown
                                      (spell_dmaul_set_vigor_of_the_ogre_king): 217086 (a melee hit) or 217087 (a
                                      ranged hit) at the hit's target.
  217086  Vigor of the Ogre King      Physical, attack power potency 80, armor applies, cannot be dodged, parried or
                                      blocked (DefenseType MAGIC, the Molten Edge / Kennel Call bite shape).
  217087  Vigor of the Ogre King      the same off ranged attack power (DefenseType RANGED, the ranged weapon mask).

Scripts: modules/mod-dungeon-bosses/src/DungeonSets/dire_maul_set_bonuses.cpp (ids and script numbers mirrored in
DireMaulSetLogic.h).
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.registry import pot_text, procs_on, scripted_by, spell
from lib.dsl.sets import item_set

# =====================================================================================================================
# Set bonus numbers (G4 C, user 2026-12-07; derivation in the DMG-SETS report). Change a number here; a number marked
# (C++) is also a constant in DireMaulSetLogic.h, and lib/test_dire_maul_sets.py checks the two agree.

# Eye of the Demon (tank)
EYE_HEALTH_LINE_PCT = 35  # (C++) the crossing: from 35% or more to below 35%
EYE_SHIELD_HEALTH_PCT = 10  # (C++) the absorb, percent of maximum health
EYE_SHIELD_DURATION_S = 10
EYE_LOCKOUT_S = 60
# Emerald Tempest (healer)
TEMPEST_HEALTH_LINE_PCT = 35  # (C++) the healed player below 35% before the heal lands
TEMPEST_MANA_PCT = 2  # percent of maximum mana per proc
TEMPEST_COOLDOWN_S = 15  # spell_proc internal cooldown
# Elder Magus's Guile (caster)
GUILE_CHANCE_PCT = 50  # per spell critical strike cast, times Proc Chance
GUILE_HASTE_PCT = 10  # spell haste (ruling 123 said "about 5%"; user S1 B 2026-12-07: 10%)
GUILE_DURATION_S = 10
# Vigor of the Ogre King (physical)
VIGOR_CHANCE_PCT = 10  # per landed melee or ranged hit (one roll per cast), times Proc Chance
VIGOR_COOLDOWN_S = 3  # spell_proc internal cooldown
VIGOR_AP_POTENCY = 80.0  # the strike, attack power potency

# =====================================================================================================================

SET_EYE_OF_THE_DEMON = 1014
SET_EMERALD_TEMPEST = 1015
SET_ELDER_MAGUSS_GUILE = 1016
SET_VIGOR_OF_THE_OGRE_KING = 1017

SET_PIECES = {
    SET_EYE_OF_THE_DEMON: ("dmaul_ring_of_demonic_potency", "dmaul_evil_eye_pendant"),
    SET_EMERALD_TEMPEST: ("dmaul_tempest_talisman", "dmaul_emerald_flame_ring"),
    SET_ELDER_MAGUSS_GUILE: ("dmaul_ring_of_demonic_guile", "dmaul_elder_magus_pendant"),
    SET_VIGOR_OF_THE_OGRE_KING: ("dmaul_band_of_vigor", "dmaul_band_of_the_ogre_king"),
}
SET_NAMES = {
    SET_EYE_OF_THE_DEMON: "Eye of the Demon",
    SET_EMERALD_TEMPEST: "Emerald Tempest",
    SET_ELDER_MAGUSS_GUILE: "Elder Magus's Guile",
    SET_VIGOR_OF_THE_OGRE_KING: "Vigor of the Ogre King",
}

_TEXT_MASKS = {
    'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '',
    'Description_Lang_Mask': 16712190, 'AuraDescription_Lang_Mask': 16712190,
}

_TARGET_UNIT_CASTER = 1
_TARGET_UNIT_TARGET_ENEMY = 6

_ATTR0_PASSIVE = 0x00000040
_ATTR0_NO_ACTIVE_DEFENSE = 0x00200000
_ATTR0_AURA_IS_DEBUFF = 0x04000000
_ATTR0_NO_IMMUNITIES = 0x20000000
_ATTR3_SUPPRESS_CASTER_PROCS = 0x00010000
_ATTR3_ALLOW_AURA_WHILE_DEAD = 0x00100000
_ATTR4_NO_CAST_LOG = 0x00000001

_DMG_CLASS_NONE = 0
_DMG_CLASS_MAGIC = 1
_DMG_CLASS_RANGED = 3
_RANGED_WEAPON_SUBCLASS_MASK = (1 << 2) | (1 << 3) | (1 << 18) | (1 << 16)  # bow, gun, crossbow, thrown
_ALL_SCHOOLS = 127
_POWER_MANA = 0

# spell_proc (SpellMgr.h)
_PROC_FLAG_DONE_MELEE_AUTO_ATTACK = 0x00000004
_PROC_FLAG_DONE_SPELL_MELEE_DMG_CLASS = 0x00000010
_PROC_FLAG_DONE_RANGED_AUTO_ATTACK = 0x00000040
_PROC_FLAG_DONE_SPELL_RANGED_DMG_CLASS = 0x00000100
_PROC_FLAG_DONE_SPELL_NONE_DMG_CLASS_POS = 0x00000400
_PROC_FLAG_DONE_SPELL_NONE_DMG_CLASS_NEG = 0x00001000
_PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_POS = 0x00004000
_PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG = 0x00010000
_PROC_FLAG_DONE_PERIODIC = 0x00040000
_PROC_FLAG_TAKEN_DAMAGE = 0x00100000
_PROC_SPELL_TYPE_DAMAGE = 0x1
_PROC_SPELL_TYPE_HEAL = 0x2
_PROC_SPELL_PHASE_HIT = 0x2
_PROC_HIT_NORMAL = 0x1
_PROC_HIT_CRITICAL = 0x2

# The wearer's heals: direct (magic or none class, helpful) and heal over time ticks (the Zealot's _HEALS_DONE).
HEALS_DONE = (_PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_POS | _PROC_FLAG_DONE_SPELL_NONE_DMG_CLASS_POS
              | _PROC_FLAG_DONE_PERIODIC)
# The wearer's spells, damage or heal (no periodic ticks).
SPELLS_DONE = (_PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_POS | _PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG
               | _PROC_FLAG_DONE_SPELL_NONE_DMG_CLASS_POS | _PROC_FLAG_DONE_SPELL_NONE_DMG_CLASS_NEG)
# The wearer's melee and ranged hits: auto attacks and abilities.
WEAPON_HITS_DONE = (_PROC_FLAG_DONE_MELEE_AUTO_ATTACK | _PROC_FLAG_DONE_SPELL_MELEE_DMG_CLASS
                    | _PROC_FLAG_DONE_RANGED_AUTO_ATTACK | _PROC_FLAG_DONE_SPELL_RANGED_DMG_CLASS)

_OFF_GCD_MS = 1500  # potency time basis of a proc payout

# Stock icons (SpellIcon.dbc, var/spell_icon_names.csv); no stock visual: none was checked in game (a designer pick).
_ICON_EVIL_EYE = 135  # Spell_Shadow_EvilEye
_ICON_SACRIFICIAL_SHIELD = 693  # Spell_Shadow_SacrificialShield
_ICON_WATER_ELEMENTAL = 94  # Spell_Frost_SummonWaterElemental
_ICON_MIND_MASTERY = 2121  # Spell_Arcane_MindMastery
_ICON_RAMPAGE = 2006  # Ability_Warrior_Rampage


def _raw(desc: str = '', aura_desc: str = '', spell_level: int = 0, **more) -> dict:
    return {'SpellClassSet': 0, 'EquippedItemClass': -1, 'SpellLevel': spell_level, 'CastingTimeIndex': 1,
            'Description_Lang_enUS': desc, 'AuraDescription_Lang_enUS': aura_desc, **_TEXT_MASKS, **more}


def _bonus(spell_id: int, name: str, desc: str, icon: int, notes: str, *, proc_type_mask: int) -> object:
    """A set bonus: the passive DUMMY aura ItemSet.dbc names (applied by AddItemsSetItem, so no item: Proc Chance
    applies to its spell_proc chance). Its description is the "(2) Set:" line; its script does the rest."""
    return spell(
        id=spell_id, name=name, school=School.NORMAL, attributes=_ATTR0_PASSIVE, cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=-1,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, implicit_target_a=_TARGET_UNIT_CASTER)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=_raw(desc, ProcTypeMask=proc_type_mask, ProcChance=100),
    )


def _payout(spell_id: int, name: str, school: int, effects: list, icon: int, notes: str, *, desc: str = '',
            aura_desc: str = '', duration_ms: int = 0, attributes: int = 0, range_yards=100.0,
            defense: int = _DMG_CLASS_MAGIC, spell_level: int = 1, **more) -> object:
    """A payout the bonus casts (triggered): procs nothing of its own (SUPPRESS_CASTER_PROCS)."""
    return spell(
        id=spell_id, name=name, school=school, attributes=attributes, cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=range_yards, duration_ms=duration_ms,
        effects=effects, spell_icon_id=icon, notes=notes,
        raw_overrides=_raw(desc, aura_desc, spell_level=spell_level, DefenseType=defense,
                           AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS | more.pop('AttributesEx3', 0), **more),
    )


def _aura(aura: int, *, base_points: int = 0, misc_value: int = 0, **more) -> Effect:
    return Effect(type=EffectType.APPLY_AURA, apply_aura=aura, base_points=base_points, misc_value=misc_value,
                  implicit_target_a=_TARGET_UNIT_CASTER, **more)


def _strike(*, ap: float) -> Effect:
    return Effect(type=EffectType.SCHOOL_DAMAGE, ap_potency=ap, potency_kind='direct', time_basis_ms=_OFF_GCD_MS,
                  implicit_target_a=_TARGET_UNIT_TARGET_ENEMY)


# =====================================================================================================================
# Eye of the Demon (1014), tank

eye_of_the_demon_shield_217071 = _payout(
    217071, 'Eye of the Demon', School.SHADOW,
    [_aura(AuraType.SCHOOL_ABSORB, misc_value=_ALL_SCHOOLS,
           potency_excluded='percent of maximum health, set by spell_dmaul_set_eye_of_the_demon_shield')],
    _ICON_SACRIFICIAL_SHIELD,
    'Dire Maul jewelry set, Eye of the Demon 2 piece: the shield. Absorbs all schools for 10 s; '
    'spell_dmaul_set_eye_of_the_demon_shield sets the amount to 10% of the wearer\'s maximum health (scales with '
    'the wearer, ruling 123; DireMaulSet::kEyeShieldHealthPct). No stock visual (a designer pick).',
    desc='Absorbs damage.', aura_desc='Absorbs damage.', duration_ms=EYE_SHIELD_DURATION_S * 1000,
    range_yards=RANGE_SELF, defense=_DMG_CLASS_NONE, spell_level=0,
)
scripted_by(eye_of_the_demon_shield_217071, 'spell_dmaul_set_eye_of_the_demon_shield')

closed_eye_217072 = spell(
    id=217072, name='Closed Eye', school=School.SHADOW,
    attributes=_ATTR0_AURA_IS_DEBUFF | _ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=EYE_LOCKOUT_S * 1000,
    effects=[_aura(AuraType.DUMMY)],
    spell_icon_id=_ICON_EVIL_EYE,
    notes='Dire Maul jewelry set, Eye of the Demon 2 piece: the visible lockout (HANDOFF 4.2). A DUMMY debuff on the '
          'wearer (AURA_IS_DEBUFF: cannot be clicked off; no DispelType: cannot be dispelled), cast with the shield; '
          'spell_dmaul_set_eye_of_the_demon passes no crossing while it is on. The Recently Rallied attributes: '
          'NO_IMMUNITIES (a school immunity cannot purge it) and ALLOW_AURA_WHILE_DEAD (death does not clear it).',
    raw_overrides=_raw(aura_desc='Eye of the Demon cannot shield you again yet.', AttributesEx4=_ATTR4_NO_CAST_LOG,
                       AttributesEx3=_ATTR3_ALLOW_AURA_WHILE_DEAD | _ATTR3_SUPPRESS_CASTER_PROCS),
)

eye_of_the_demon_217070 = _bonus(
    217070, 'Eye of the Demon',
    f'When a hit takes you below {EYE_HEALTH_LINE_PCT}% health, a demon\'s eye shields you, absorbing damage equal '
    f'to {EYE_SHIELD_HEALTH_PCT}% of your maximum health for $217071d. This effect cannot occur again for $217072d.',
    _ICON_EVIL_EYE,
    'Dire Maul jewelry set, Eye of the Demon 2 piece (tank; Ring of Demonic Potency + Evil Eye Pendant). spell_proc: '
    'taken damage, 100% (a health line, not a chance), no proc cooldown; spell_dmaul_set_eye_of_the_demon passes '
    'only the hit that takes the wearer (alive) from 35% or more to below 35%, and only while Closed Eye 217072 is '
    'not on the wearer: 217071 then 217072 on the wearer.',
    proc_type_mask=_PROC_FLAG_TAKEN_DAMAGE,
)
procs_on(eye_of_the_demon_217070, proc_flags=_PROC_FLAG_TAKEN_DAMAGE, chance=100.0)
scripted_by(eye_of_the_demon_217070, 'spell_dmaul_set_eye_of_the_demon')

# =====================================================================================================================
# Emerald Tempest (1015), healer

emerald_tempest_mana_217076 = _payout(
    217076, 'Emerald Tempest', School.NATURE,
    [Effect(type=EffectType.ENERGIZE_PCT, base_points=TEMPEST_MANA_PCT - 1, misc_value=_POWER_MANA,
            implicit_target_a=_TARGET_UNIT_CASTER)],
    _ICON_WATER_ELEMENTAL,
    'Dire Maul jewelry set, Emerald Tempest 2 piece: 2% of the wearer\'s maximum mana (ENERGIZE_PCT, base 1 + die 1; '
    'the Molten Tended Flame shape), cast on the wearer by spell_dmaul_set_emerald_tempest.',
    desc='Restores $s1% of your maximum mana.', range_yards=RANGE_SELF, defense=_DMG_CLASS_NONE, spell_level=0,
)

emerald_tempest_217075 = _bonus(
    217075, 'Emerald Tempest',
    f'When your heal lands on a player below {TEMPEST_HEALTH_LINE_PCT}% health (you included), you restore '
    f'$217076s1% of your maximum mana. This effect cannot occur more than once every {TEMPEST_COOLDOWN_S} sec.',
    _ICON_WATER_ELEMENTAL,
    'Dire Maul jewelry set, Emerald Tempest 2 piece (healer; Tempest Talisman + Emerald Flame Ring). spell_proc: the '
    'wearer\'s heals (direct, hit phase, and heal over time ticks; heal type), 100% (a health line), 15 s internal '
    'cooldown (a proc cooldown: it starts only when the check passes); spell_dmaul_set_emerald_tempest passes a heal '
    'whose target is a player (the wearer included, no pets) who was below 35% health before the heal landed, and '
    'only for a wearer with mana: 217076 on the wearer.',
    proc_type_mask=HEALS_DONE,
)
procs_on(emerald_tempest_217075, proc_flags=HEALS_DONE, spell_type_mask=_PROC_SPELL_TYPE_HEAL,
         spell_phase_mask=_PROC_SPELL_PHASE_HIT, chance=100.0, cooldown_ms=TEMPEST_COOLDOWN_S * 1000)
scripted_by(emerald_tempest_217075, 'spell_dmaul_set_emerald_tempest')

# =====================================================================================================================
# Elder Magus's Guile (1016), caster

elder_magus_guile_buff_217081 = _payout(
    217081, 'Elder Magus\'s Guile', School.ARCANE,
    [_aura(AuraType.MOD_CASTING_SPEED_NOT_STACK, base_points=GUILE_HASTE_PCT - 1)],
    _ICON_MIND_MASTERY,
    'Dire Maul jewelry set, Elder Magus\'s Guile 2 piece: spell haste +10% (MOD_CASTING_SPEED_NOT_STACK, base 9 + die '
    '1: the exclusive spell haste group of Systems.md section 3, G10 A; the Zealot\'s Last Page aura type), 10 s, '
    'refreshed by a new proc. A percent, the same on every item level (set spells have no tier copies).',
    desc='Spell haste increased by $s1%.', aura_desc='Spell haste increased by $s1%.',
    duration_ms=GUILE_DURATION_S * 1000, range_yards=RANGE_SELF, defense=_DMG_CLASS_NONE, spell_level=0,
)

elder_magus_guile_217080 = _bonus(
    217080, 'Elder Magus\'s Guile',
    'Your spell critical strikes have a chance to increase your spell haste by $217081s1% for $217081d.',
    _ICON_MIND_MASTERY,
    'Dire Maul jewelry set, Elder Magus\'s Guile 2 piece (caster; Ring of Demonic Guile + Elder Magus Pendant). '
    'spell_proc: the wearer\'s damage and heal spells (magic and none class, harmful and helpful; no periodic ticks), '
    'hit phase, critical hits only, 50% (times Proc Chance: a set bonus), no internal cooldown (the buff refreshes); '
    'spell_dmaul_set_elder_magus_guile accepts one event per cast (the hit on the cast\'s own target, or a cast\'s '
    'first hit when it has none: one roll per cast) and casts 217081 on the wearer.',
    proc_type_mask=SPELLS_DONE,
)
procs_on(elder_magus_guile_217080, proc_flags=SPELLS_DONE,
         spell_type_mask=_PROC_SPELL_TYPE_DAMAGE | _PROC_SPELL_TYPE_HEAL, spell_phase_mask=_PROC_SPELL_PHASE_HIT,
         hit_mask=_PROC_HIT_CRITICAL, chance=float(GUILE_CHANCE_PCT))
scripted_by(elder_magus_guile_217080, 'spell_dmaul_set_elder_magus_guile')

# =====================================================================================================================
# Vigor of the Ogre King (1017), physical

vigor_of_the_ogre_king_strike_217086 = _payout(
    217086, 'Vigor of the Ogre King', School.NORMAL,
    [_strike(ap=VIGOR_AP_POTENCY)], _ICON_RAMPAGE,
    'Dire Maul jewelry set, Vigor of the Ogre King 2 piece: the strike after a melee hit, cast by the wearer at the '
    'hit\'s target (spell_dmaul_set_vigor_of_the_ogre_king). Physical, attack power potency 80 (ruling 123), T 1.5 s, '
    'DefenseType MAGIC and NO_ACTIVE_DEFENSE (the Molten Edge / Kennel Call bite shape: no dodge, parry or block '
    'roll, it follows a landed hit; armor still applies to Physical).',
    desc='Deals {pot1} Physical damage.', attributes=_ATTR0_NO_ACTIVE_DEFENSE,
)

vigor_of_the_ogre_king_ranged_217087 = _payout(
    217087, 'Vigor of the Ogre King', School.NORMAL,
    [_strike(ap=VIGOR_AP_POTENCY)], _ICON_RAMPAGE,
    'Dire Maul jewelry set, Vigor of the Ogre King 2 piece: the strike after a ranged hit, off ranged attack power '
    '(DefenseType RANGED and the ranged weapon subclass mask, the Kennel Call / Obsidian Shard ranged shape; '
    'EquippedItemClass -1 keeps the cast free of a weapon requirement). Potency as 217086.',
    desc='Deals {pot1} Physical damage.', attributes=_ATTR0_NO_ACTIVE_DEFENSE, defense=_DMG_CLASS_RANGED,
    EquippedItemSubclass=_RANGED_WEAPON_SUBCLASS_MASK,
)

vigor_of_the_ogre_king_217085 = _bonus(
    217085, 'Vigor of the Ogre King',
    'Your melee and ranged hits have a chance to strike again for '
    + pot_text(vigor_of_the_ogre_king_strike_217086)
    + f' Physical damage. This effect cannot occur more than once every {VIGOR_COOLDOWN_S} sec.',
    _ICON_RAMPAGE,
    'Dire Maul jewelry set, Vigor of the Ogre King 2 piece (physical; Band of Vigor + Band of the Ogre King). '
    'spell_proc: the wearer\'s melee and ranged auto attacks and abilities, damage, hit phase, normal or critical '
    'hits, 10% (times Proc Chance: a set bonus), 3 s internal cooldown; spell_dmaul_set_vigor_of_the_ogre_king '
    'accepts one event per cast and casts 217086 (a melee hit) or 217087 (a ranged hit) at the hit\'s target.',
    proc_type_mask=WEAPON_HITS_DONE,
)
procs_on(vigor_of_the_ogre_king_217085, proc_flags=WEAPON_HITS_DONE, spell_type_mask=_PROC_SPELL_TYPE_DAMAGE,
         spell_phase_mask=_PROC_SPELL_PHASE_HIT, hit_mask=_PROC_HIT_NORMAL | _PROC_HIT_CRITICAL,
         chance=float(VIGOR_CHANCE_PCT), cooldown_ms=VIGOR_COOLDOWN_S * 1000)
scripted_by(vigor_of_the_ogre_king_217085, 'spell_dmaul_set_vigor_of_the_ogre_king')

# =====================================================================================================================
# The sets (new ItemSet ids from ids.yaml's `item_set` block; the pieces are declared by the LIST files)

SET_BONUSES = {
    SET_EYE_OF_THE_DEMON: eye_of_the_demon_217070,
    SET_EMERALD_TEMPEST: emerald_tempest_217075,
    SET_ELDER_MAGUSS_GUILE: elder_magus_guile_217080,
    SET_VIGOR_OF_THE_OGRE_KING: vigor_of_the_ogre_king_217085,
}

for _set_id, _pieces in SET_PIECES.items():
    item_set(_set_id, name=SET_NAMES[_set_id], items=_pieces, bonuses=((2, SET_BONUSES[_set_id]),))
