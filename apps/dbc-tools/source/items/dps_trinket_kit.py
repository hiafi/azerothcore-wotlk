"""
Shared shapes of the caster and melee trinket effects (dps trinket effects stage 1, 2026-12-10;
.agents/plans/dps-trinket-effects/). A helper module like ladders.py: it declares nothing itself. The spells live in
each dungeon's own effects file (gnomeregan_effects.py, ragefire_chasm_effects.py, scarlet_monastery_effects.py,
zul_farrak_effects.py, uldaman_effects.py, blackrock_spire_effects.py, stratholme_effects.py), each in its dungeon's
`<dungeon>_items` reservation; the scripts are modules/mod-dungeon-bosses src/DpsTrinkets/dps_trinkets.cpp (ids
mirrored in DpsTrinketsLogic.h).

**Damage scaling (user rule 2026-12-10)**: every damage payout is a flat number per item level. It is a base potency
line only (no spell power or attack power coefficient: sp_potency and ap_potency 0, so EffectBonusMultiplier is 0 and
no spell_bonus_data row), rebase exempt (the Heart of the Scale precedent, blackrock_spire_effects.py), so its size is
the tier copy's base potency alone (`scale="budget"`: base potency x the tier's budget ratio). The wearer's level
(C(L), flat at the 60 cap), done-% modifiers, Versatility and crit still move it, as for every potency spell. Every
payout carries ALWAYS_HIT. This fork already makes players and their minions land every spell and melee hit on a
non-player target (WorldObject::MagicSpellHitResult, Unit::MeleeSpellHitResult), so on a creature the attribute
changes nothing; it keeps a payout from missing a player target and from a reflect roll. Immunity is still checked
first.

**Sizing** (the wailing_caverns_effects.py "Sizing" method at the Heroic tier): the 0.7 effect discount takes
0.3 x 66 x 0.5625 = about 11 stat points off a trinket, about 1.1% of a 2,000 output: about 22 damage a second, spread
over the effect's rate or uptime. A rebase exempt base potency point is about 2.675 damage a direct hit at level 60
(T 1.5 sec: 100 potency = 267.5 on average) and about 1.78 a periodic tick per second of tick interval (100 potency at a
2 sec tick = 357 a tick).

**Proc rules** (docs/Systems.md section 5): item auras get no Proc Chance; a cast rolls once (the scripts' CastStamp);
triggered spells and periodic ticks never roll; every payout carries SUPPRESS_CASTER_PROCS (the engine honors it for
direct hits only: a damage over time payout's ticks still raise DONE_PERIODIC, so a script that counts ticks, the
Backup Drive's, rejects the attribute itself); an internal cooldown
wherever attempts scale with target count or haste. Item AoEs and reactive damage only touch enemies already in
combat, never one under a crowd control that damage breaks, never a unit on a player's side (the Wailing Caverns
payout rule).
"""

from lib.dsl import RANGE_SELF
from lib.dsl.registry import spell

TEXT_MASKS = {
    'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '',
    'Description_Lang_Mask': 16712190, 'AuraDescription_Lang_Mask': 16712190,
}

# Implicit targets (SharedDefines.h Targets)
TARGET_UNIT_CASTER = 1
TARGET_UNIT_TARGET_ENEMY = 6
TARGET_UNIT_SRC_AREA_ENEMY = 15
TARGET_SRC_CASTER = 22
TARGET_UNIT_TARGET_ANY = 25

ATTR0_PASSIVE = 0x00000040
ATTR0_NO_ACTIVE_DEFENSE = 0x00200000    # no dodge, parry or block on a physical payout
ATTR0_AURA_IS_DEBUFF = 0x04000000
ATTR1_NO_REFLECTION = 0x00000080
ATTR2_IGNORE_LINE_OF_SIGHT = 0x00000004
ATTR2_CANT_CRIT = 0x20000000
ATTR3_SUPPRESS_CASTER_PROCS = 0x00010000
ATTR3_ALWAYS_HIT = 0x00040000           # never misses; immunity is checked before it (WorldObject::SpellHitResult)
ATTR3_IGNORE_CASTER_MODIFIERS = 0x20000000
ATTR4_NO_CAST_LOG = 0x00000100

DMG_CLASS_NONE = 0
DMG_CLASS_MAGIC = 1
DMG_CLASS_MELEE = 2
DISPEL_POISON = 4

# MOD_RATING masks (the stock rating auras' values): Crit CR_CRIT_MELEE | CR_CRIT_RANGED | CR_CRIT_SPELL (8, 9, 10),
# Haste CR_HASTE_MELEE | CR_HASTE_RANGED | CR_HASTE_SPELL (17, 18, 19); both on the level 60 secondary curve, so each
# tier's copy takes the secondary-curve ratio.
CRIT_RATING_MASK = (1 << 8) | (1 << 9) | (1 << 10)
HASTE_RATING_MASK = (1 << 17) | (1 << 18) | (1 << 19)
STAT_STRENGTH = 0

# spell_proc (SpellMgr.h)
PROC_FLAG_KILL = 0x00000002
PROC_FLAG_DONE_MELEE_AUTO_ATTACK = 0x00000004
PROC_FLAG_DONE_SPELL_MELEE_DMG_CLASS = 0x00000010
PROC_FLAG_DONE_RANGED_AUTO_ATTACK = 0x00000040
PROC_FLAG_DONE_SPELL_RANGED_DMG_CLASS = 0x00000100
PROC_FLAG_DONE_SPELL_NONE_DMG_CLASS_NEG = 0x00001000
PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG = 0x00010000
PROC_FLAG_DONE_PERIODIC = 0x00040000
PROC_SPELL_TYPE_DAMAGE = 0x1
PROC_SPELL_TYPE_NO_DMG_HEAL = 0x4
PROC_SPELL_PHASE_HIT = 0x2
PROC_HIT_NORMAL = 0x1
PROC_HIT_CRITICAL = 0x2
PROC_HIT_NORMAL_OR_CRITICAL = PROC_HIT_NORMAL | PROC_HIT_CRITICAL
PROC_ATTR_TRIGGERED_CAN_PROC = 0x2

HARMFUL_SPELLS = PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG | PROC_FLAG_DONE_SPELL_NONE_DMG_CLASS_NEG      # 0x11000
MELEE_HITS = PROC_FLAG_DONE_MELEE_AUTO_ATTACK | PROC_FLAG_DONE_SPELL_MELEE_DMG_CLASS                     # 0x14
RANGED_HITS = PROC_FLAG_DONE_RANGED_AUTO_ATTACK | PROC_FLAG_DONE_SPELL_RANGED_DMG_CLASS                  # 0x140
WEAPON_HITS = MELEE_HITS | RANGED_HITS                                                                  # 0x154
ALL_DAMAGE = WEAPON_HITS | HARMFUL_SPELLS | PROC_FLAG_DONE_PERIODIC                                      # 0x51154

# A payout's time basis (the Deadmines items' precedent: an off-GCD proc payout) and range (far enough that the
# wearer's own target is always in it; a triggered cast still checks range).
PAYOUT_MS = 1500
PAYOUT_RANGE = 100.0
ITEM_USE_COOLDOWN_MS = 120000


def raw(desc: str = '', aura_desc: str = '', spell_level: int = 0, **more) -> dict:
    return {'SpellClassSet': 0, 'EquippedItemClass': -1, 'SpellLevel': spell_level, 'CastingTimeIndex': 1,
            'Description_Lang_enUS': desc, 'AuraDescription_Lang_enUS': aura_desc, **TEXT_MASKS, **more}


def payout_raw(desc: str, aura_desc: str = '', *, defense: int = DMG_CLASS_MAGIC, attributes_ex2: int = 0,
               **more) -> dict:
    """A damage payout's raw columns: spell level 1 (potency), never reflected, never misses, procs nothing."""
    return raw(desc, aura_desc, spell_level=1, DefenseType=defense, AttributesEx=ATTR1_NO_REFLECTION,
               AttributesEx2=attributes_ex2, AttributesEx3=ATTR3_SUPPRESS_CASTER_PROCS | ATTR3_ALWAYS_HIT, **more)


def equip_aura(spell_id: int, name: str, school: int, effects: list, desc: str, icon: int, notes: str, *,
               proc_type_mask: int, proc_chance: int) -> object:
    """A passive Equip aura on the wearer (an item's equip spell)."""
    return spell(
        id=spell_id, name=name, school=school, attributes=ATTR0_PASSIVE, cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=-1,
        effects=effects, spell_icon_id=icon, notes=notes,
        raw_overrides=raw(desc, ProcTypeMask=proc_type_mask, ProcChance=proc_chance),
    )


def use_raw(desc: str, aura_desc: str = '', **more) -> dict:
    """A Use's raw columns: off the GCD (StartRecoveryCategory 0), procs nothing."""
    attributes_ex3 = ATTR3_SUPPRESS_CASTER_PROCS | more.pop('AttributesEx3', 0)
    return raw(desc, aura_desc, StartRecoveryCategory=0, StartRecoveryTime=0, AttributesEx3=attributes_ex3, **more)
