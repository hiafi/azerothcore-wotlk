"""
The Scarlet Monastery list item effects: Whitemane's Vigil Candle's Use (healer trinket effects, 2026-12-09;
.agents/plans/healer-trinket-effects/, user pick A) and Deadman's Hand's Use (tank trinket effects, 2026-12-10;
.agents/plans/tank-trinket-effects/, user pick A). The items are scarlet_monastery.py (High Inquisitor Whitemane,
Arcanist Doan); the hard mode effects are scarlet_monastery_hard_mode_effects.py.

The effect is `scale="budget"` on the `vanilla_dungeon` ladder: the declared numbers are the Heroic tier's (66 Epic,
the ladder's effect reference); the Normal tier (44 Rare) and the three empowered tiers (76 / 86 / 96 Epic) carry
copies (lib/item_spell_copies.py) of the Use and its heal, the heal scaled through potency. The duration and the
cooldown stay. The script is modules/mod-dungeon-bosses src/HealerTrinkets/healer_trinkets.cpp (ids mirrored in
HealerTrinketsLogic.h).

Ids: the `scarlet_monastery_items` reservation 212000-212099 (source/ids.yaml); 212000-212023 are
scarlet_monastery_hard_mode_effects.py, this file takes 212024-212027, 212028-212099 spare.

  212024  Whitemane's Vigil  Use (3 min, off the GCD): 10 sec on a friendly unit within 40 yd (the wearer included;
                             never a dead one, the engine refuses it), SCHOOL_ABSORB every school with no amount.
                             spell_sm_item_whitemanes_vigil: the first hit that would kill the unit is absorbed
                             only in its lethal part, so the unit is left at 1 health; the vigil ends, and on the
                             unit's next update it casts the tier's 212025 on itself for the wearer. A hit that
                             would not kill, or that the unit's other absorbs would stop, passes untouched.
  212025  Vigil's Mercy      the heal: spell power potency 98 (heal, T 1.5 sec).
  212026  Deadman's Hand     Use (2 min, off the GCD): 10 sec on the wearer, PROC_TRIGGER_SPELL. A melee attack taken
                             (auto attack or melee-class ability, triggered ones included) that lands (normal,
                             critical, partly or fully blocked, or absorbed), 100%, casts 212027 on the attacker.
                             Pure data.
  212027  Deadman's Chill    the debuff on the attacker: melee attack speed -20% (MOD_MELEE_HASTE, the Thunder Clap
                             aura) for 8 sec; a new hit refreshes it.

**Sizing** (the wailing_caverns_effects.py "Sizing" method at the Heroic tier): the effect is worth about the stat
budget the 0.7 discount took off the trinket, 0.3 x 66 x 0.5625 = about 11 stat points, about 22 a second on the
method's 2,000 output, so about 4,000 over the 3 minute cooldown. The vigil pays only when a lethal hit lands inside
its 10 sec, and the save itself is most of its worth; Vigil's Mercy heals for about 2,000 at the Heroic reference tier
(user decision 2026-12-09): potency 98 is about 2,006 at level 60 and 600 spell power (20.47 a point). Every
payout carries SUPPRESS_CASTER_PROCS. The looks were not checked in game.

**Deadman's Hand** replaces the kept stock Equip 27867 (Freeze: a 5% chance to root the attacker, which does nothing
to a boss). One spell for every tier, no `scale`: nothing in it grows with the item level (a percent and times).
It must work on bosses, so the chill carries no mechanic (a boss's mechanic immunities never stop it) and no dispel
type, and its damage class is NONE, so it never misses or is resisted (Unit::SpellHitResult). A unit immune to Frost
(a frost elemental) is still immune to it. MOD_MELEE_HASTE is the aura Thunder Clap uses, and the chill is in
Thunder Clap's attack speed slow group 1059 (EXCLUSIVE_SAME_EFFECT, user ruling 2026-12-10), like every custom slow:
only the strongest slow on a unit counts, so it never stacks with Thunder Clap, Frost Fever or Infected Wounds (the
chill's -20% wins over a -10% Thunder Clap). The row lives in source/classes/warrior/warrior_protection.py, because
source/items loads with no spell_group ids. Two wearers' chills on one attacker are the same spell, so only one counts
too. The proc row takes melee hits only (0x28), so only a unit
striking the wearer in melee is chilled, and it is in combat with the wearer by then. TRIGGERED_CAN_PROC: a boss's
melee ability cast as a triggered spell counts too. No loop: the chill deals no damage and carries
SUPPRESS_CASTER_PROCS.

**Deadman's Hand sizing** (the same method, against the tank targets: about 750 DPS and 80 sec survival): the 0.7
discount takes about 11 stat points, about 1.1% of the tank's survival. 20% slower swings cut the melee damage of a
chilled attacker by 1 - 1 / 1.2 = about 17%. The chill lands on the first hit after the press and lasts 8 sec past the
last hit inside the 10 sec window, so about 17 of every 120 sec: about 2.4% less melee damage taken on average, about
twice the method's 1.1% (the plan's values; it pays only while the tank presses it, and only against melee).
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.registry import pot_text, procs_on, scripted_by, spell

_TEXT_MASKS = {
    'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '',
    'Description_Lang_Mask': 16712190, 'AuraDescription_Lang_Mask': 16712190,
}

# Implicit targets (SharedDefines.h Targets)
_TARGET_UNIT_CASTER = 1
_TARGET_UNIT_TARGET_ENEMY = 6
_TARGET_UNIT_TARGET_ALLY = 21

_ATTR0_AURA_IS_DEBUFF = 0x04000000
_ATTR1_NO_REFLECTION = 0x00000080
_ATTR3_SUPPRESS_CASTER_PROCS = 0x00010000

_DMG_CLASS_MAGIC = 1
_SCHOOL_MASK_ALL = 127

# Stock looks and icons, read from Spell.dbc by spell (none checked in game yet).
_SV_DIVINE_PROTECTION = 11817   # Divine Protection 498 (a guarding light on the ally)
_SV_GREATER_HEAL = 57           # Greater Heal 2060
_ICON_GHOST = 241               # Spirit of Redemption 27827 (a watching spirit)
_ICON_DIVINE_HYMN = 3209        # Divine Hymn 64843

# spell_proc (SpellMgr.h): a melee attack taken that struck (Heart of the Scale's row, blackrock_spire_effects.py).
_PROC_FLAG_TAKEN_MELEE_AUTO_ATTACK = 0x00000008
_PROC_FLAG_TAKEN_SPELL_MELEE_DMG_CLASS = 0x00000020
_PROC_SPELL_TYPE_MASK_ALL = 0x7
_PROC_HIT_NORMAL = 0x1          # a partly blocked, glancing or crushing hit is normal too (DamageInfo)
_PROC_HIT_CRITICAL = 0x2
_PROC_HIT_BLOCK = 0x40          # partial or full block: a fully blocked hit carries no NORMAL, but it still struck
_PROC_HIT_ABSORB = 0x400        # partial or full absorb: a hit a shield soaked still struck
_PROC_ATTR_TRIGGERED_CAN_PROC = 0x2     # a boss's melee ability cast as a triggered spell counts too
_MELEE_TAKEN = _PROC_FLAG_TAKEN_MELEE_AUTO_ATTACK | _PROC_FLAG_TAKEN_SPELL_MELEE_DMG_CLASS    # 0x28
_STRUCK = _PROC_HIT_NORMAL | _PROC_HIT_CRITICAL | _PROC_HIT_BLOCK | _PROC_HIT_ABSORB        # 0x443

# Deadman's Hand looks: stock Freeze 27868 (the stock Equip's root; icon 35), Chilled 6136 (SV 675), Frost Armor 168
# (SV 124).
_ICON_FREEZE = 35
_SV_CHILLED = 675
_SV_FROST_ARMOR = 124

# A payout's time basis (the Deadmines items' precedent: an off-GCD proc payout).
_PROC_PAYOUT_MS = 1500

# Whitemane's Vigil Candle
_VIGIL_MS = 10000
_VIGIL_COOLDOWN_MS = 180000
_VIGIL_RANGE = 40.0
_MERCY_POTENCY = 98.0

# Deadman's Hand
_HAND_MS = 10000
_HAND_COOLDOWN_MS = 120000
_CHILL_MS = 8000
_CHILL_ATTACK_SPEED_PCT = 20
_CHILL_RANGE = 40.0


def _raw(desc: str = '', aura_desc: str = '', spell_level: int = 0, **more) -> dict:
    return {'SpellClassSet': 0, 'EquippedItemClass': -1, 'SpellLevel': spell_level, 'CastingTimeIndex': 1,
            'Description_Lang_enUS': desc, 'AuraDescription_Lang_enUS': aura_desc, **_TEXT_MASKS, **more}


# =====================================================================================================================
# High Inquisitor Whitemane

# --- Whitemane's Vigil Candle (trinket, Use) -------------------------------------------------------------------------

vigils_mercy_212025 = spell(
    id=212025, name="Vigil's Mercy", school=School.HOLY, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=0.0, duration_ms=0,
    effects=[Effect(type=EffectType.HEAL, sp_potency=_MERCY_POTENCY, potency_kind='heal',
                    time_basis_ms=_PROC_PAYOUT_MS, implicit_target_a=_TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_DIVINE_HYMN,
    notes='Scarlet Monastery list, Whitemane\'s Vigil Candle: the heal, cast by the saved unit on itself (triggered) '
          'from spell_sm_item_whitemanes_vigil with the wearer as the original caster, so it takes the wearer\'s '
          'spell power, healing bonuses and crit (Spell::EffectHeal), and none if the wearer has left the map. Spell '
          'power potency 98 (heal, T 1.5 s, an off-GCD payout): about 2,000 at 66 and 600 spell power (user decision). '
          'DefenseType MAGIC (a DmgClass NONE heal would get no spell power). SUPPRESS_CASTER_PROCS. '
          'The base amount (the potency\'s level part) reads the casting ally\'s level, the bonus the wearer\'s: '
          'near-level groups differ by a few points; casting it from the wearer instead would bring back range, '
          'sight and a dead wearer (review finding 4, kept). '
          'Look: stock Greater Heal SV 57, Divine Hymn icon 3209.',
    raw_overrides=_raw('Heals you for {pot1}.', spell_level=1, DefenseType=_DMG_CLASS_MAGIC,
                       SpellVisualID_1=_SV_GREATER_HEAL, AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS),
)

whitemanes_vigil_212024 = spell(
    id=212024, name="Whitemane's Vigil", school=School.HOLY, cast_time_ms=0, cooldown_ms=_VIGIL_COOLDOWN_MS,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=_VIGIL_RANGE, duration_ms=_VIGIL_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.SCHOOL_ABSORB, base_points=0,
                    misc_value=_SCHOOL_MASK_ALL, implicit_target_a=_TARGET_UNIT_TARGET_ALLY,
                    potency_excluded='a cheat death: spell_sm_item_whitemanes_vigil absorbs only a blow that would '
                                     'kill (an unlimited absorb, no amount)')],
    spell_icon_id=_ICON_GHOST,
    notes='Scarlet Monastery list, Whitemane\'s Vigil Candle (High Inquisitor Whitemane, trinket, Intellect), the Use '
          '(healer trinket effects, user pick A): 3 min cooldown, off the GCD (StartRecoveryCategory 0), a friendly '
          'unit within 40 yd (the wearer when it has no friendly target); the engine refuses a dead one '
          '(SPELL_FAILED_TARGETS_DEAD). A visible 10 s aura, SCHOOL_ABSORB every school, unlimited (the script sets '
          '-1, Guardian Spirit\'s shape). spell_sm_item_whitemanes_vigil: a hit smaller than the unit\'s health, or '
          'one its other absorbs (shields, Mana Shield) would stop, passes untouched; of the first one that would kill '
          'it only the lethal part is absorbed, leaving it at 1 health (user decision 2026-12-09), the vigil ends, '
          'and on the unit\'s next update (after the blow lands, so the heal cannot overheal into it) the unit '
          'casts the tier\'s 212025 on itself for the wearer. A player outside the map\'s bounds (a fall '
          'off the world) dies anyway. No dispel type (an enemy cannot purge it). The bots\' "use trinket" action '
          'presses only self buffs, so a bot healer keeps it (the report). SUPPRESS_CASTER_PROCS. scale="budget": the '
          'copy carries its own heal. Look: stock Divine Protection SV 11817, Spirit of Redemption icon 241.',
    raw_overrides=_raw('Keep a vigil over a friendly target for $d. The first blow that would kill them leaves them '
                       'at 1 health instead, then heals them for ' + pot_text(vigils_mercy_212025) + '.',
                       'The first blow that would kill you leaves you at 1 health instead, then heals you for '
                       + pot_text(vigils_mercy_212025) + '.',
                       SpellVisualID_1=_SV_DIVINE_PROTECTION, StartRecoveryCategory=0, StartRecoveryTime=0,
                       AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS),
)
scripted_by(whitemanes_vigil_212024, 'spell_sm_item_whitemanes_vigil')


# =====================================================================================================================
# Arcanist Doan

# --- Deadman's Hand (trinket, Use) -----------------------------------------------------------------------------------

deadmans_chill_212027 = spell(
    id=212027, name="Deadman's Chill", school=School.FROST, attributes=_ATTR0_AURA_IS_DEBUFF, cast_time_ms=0,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=_CHILL_RANGE,
    duration_ms=_CHILL_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_MELEE_HASTE,
                    base_points=-_CHILL_ATTACK_SPEED_PCT - 1, implicit_target_a=_TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=_ICON_FREEZE,
    notes='Scarlet Monastery list, Deadman\'s Hand: the chill, cast by the wearer (triggered by 212026) on the unit '
          'that struck it in melee. 8 s, melee attack speed -20% (MOD_MELEE_HASTE 138, the Thunder Clap aura; '
          'BasePoints -21 + DieSides 1), no stacks: a new hit refreshes it. No mechanic (a boss\'s mechanic '
          'immunities never stop it), no dispel type, damage class NONE (never misses or is resisted). In Thunder '
          'Clap\'s slow group 1059: the strongest slow counts (module docstring). One spell for every tier. 40 yd (a '
          'triggered cast still checks range). NO_REFLECTION, SUPPRESS_CASTER_PROCS. Look: stock Chilled SV 675, '
          'Freeze icon 35.',
    raw_overrides=_raw('Melee attack speed slowed by $s1%.', 'Melee attack speed slowed by $s1%.', spell_level=1,
                       SpellVisualID_1=_SV_CHILLED, AttributesEx=_ATTR1_NO_REFLECTION,
                       AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS),
)

deadmans_hand_212026 = spell(
    id=212026, name="Deadman's Hand", school=School.FROST, cast_time_ms=0, cooldown_ms=_HAND_COOLDOWN_MS,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=_HAND_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PROC_TRIGGER_SPELL,
                    trigger_spell=deadmans_chill_212027.id, implicit_target_a=_TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_FREEZE,
    notes='Scarlet Monastery list, Deadman\'s Hand (Arcanist Doan, trinket, no primary), the Use (tank trinket '
          'effects, user pick A; replaces the stock Equip 27867): 2 min cooldown, off the GCD (StartRecoveryCategory '
          '0), a visible 10 s buff on the wearer, PROC_TRIGGER_SPELL. spell_proc: melee attacks taken (auto attacks '
          'and melee-class abilities, 0x28, triggered ones included: TRIGGERED_CAN_PROC), every spell type, no '
          'phase mask (TAKEN flags ignore it), hit mask normal, critical, block or absorb (a partly blocked hit is '
          'normal, a fully blocked one carries only block; a dodge, parry or miss never struck), 100%, no '
          'internal cooldown (each hit refreshes the chill); the engine casts 212027 at the proc target, which for a '
          'hit taken is the attacker. Item auras get no Proc Chance. A positive aura on the caster, so the bots\' '
          '"use trinket" action presses it. One spell for every tier (no scale). SUPPRESS_CASTER_PROCS. Pure data. '
          'Look: stock Frost Armor SV 124, Freeze icon 35.',
    raw_overrides=_raw('For $d, enemies that strike you in melee are chilled, attacking $212027s1% slower for '
                       '$212027d.', 'Melee attackers are chilled.', SpellVisualID_1=_SV_FROST_ARMOR,
                       StartRecoveryCategory=0, StartRecoveryTime=0, ProcTypeMask=_MELEE_TAKEN, ProcChance=100,
                       AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS),
)
procs_on(deadmans_hand_212026, proc_flags=_MELEE_TAKEN, spell_type_mask=_PROC_SPELL_TYPE_MASK_ALL, hit_mask=_STRUCK,
         attributes_mask=_PROC_ATTR_TRIGGERED_CAN_PROC, chance=100.0)
