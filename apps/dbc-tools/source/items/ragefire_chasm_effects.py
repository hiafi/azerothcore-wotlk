"""
The Ragefire Chasm list item effects (healer trinket effects, 2026-12-09; .agents/plans/healer-trinket-effects/, user
pick A): Shard of the Blood Filled Orb's Equip. The item is ragefire_chasm.py (Jergosh the Invoker); the hard mode
effects are ragefire_chasm_hard_mode_effects.py.

The effect is `scale="budget"` on the `vanilla_dungeon` ladder: the declared numbers are the Heroic tier's (66 Epic,
the ladder's effect reference); the Normal tier (18 Rare) and the three empowered tiers (76 / 86 / 96 Epic) carry
copies (lib/item_spell_copies.py). The buff's Haste rating rides the secondary curve's ratio; the chance and the
internal cooldown stay. The script is modules/mod-dungeon-bosses src/HealerTrinkets/healer_trinkets.cpp (ids
mirrored in HealerTrinketsLogic.h).

Ids: the `ragefire_chasm_items` reservation 213500-213539 (source/ids.yaml); 213500-213507 are
ragefire_chasm_hard_mode_effects.py, this file takes 213508-213509, 213510-213539 spare.

  213508  Shard of the Blood Filled Orb  Equip: PROC_TRIGGER_SPELL. Landed helpful spells (magic and none class,
                                         positive: heals, heal over time applications, buffs and shields; periodic
                                         ticks and triggered spells never roll), 15%, 40 sec internal cooldown.
                                         spell_rfc_item_shard_of_the_blood_filled_orb: the wearer's own spell (not an
                                         item's) on a living friendly unit, the wearer included; one roll per cast.
  213509  Orb's Quickening               10 sec on the wearer: Haste rating +60 (MOD_RATING, the stock haste mask).

**"Your helpful spells"** (user ruling 2026-12-09, docs/Systems.md section 5): any landed spell the wearer casts on an
ally (positive, friendly target, self included), not only heals. Self-only spells never count (user decision
2026-12-09, option B): a spell whose every effect lands on the caster only (a seal, a form, a mount, tracking, a craft,
a self buff); a heal or another spell that can take an ally still counts when cast on yourself (IsSelfOnlySpell,
HealerTrinketsLogic.h). Item procs get no Proc Chance; one roll per cast.

**Sizing** (the wailing_caverns_effects.py "Sizing" method at the Heroic tier): the effect is worth about the stat
budget the 0.7 discount took off the trinket, 0.3 x 66 x 0.5625 = about 11 stat points. At about 0.65 landed helpful
casts a second a proc comes every 40 + 1 / (0.65 x 0.15) = about 50 sec, so the buff is up about 20% of the time:
60 x 0.2 = about 12 Haste rating on average (Thunder Lizard's Horn: 100 x 15 / 120 = 12.5; Token of the Reprieve:
60 Crit rating for 10 sec on a 30 sec internal cooldown). 60 Haste rating is 6% at level 60. Every payout carries
SUPPRESS_CASTER_PROCS. The looks were not checked in game.
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.registry import procs_on, scripted_by, spell

_TEXT_MASKS = {
    'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '',
    'Description_Lang_Mask': 16712190, 'AuraDescription_Lang_Mask': 16712190,
}

# Implicit targets (SharedDefines.h Targets)
_TARGET_UNIT_CASTER = 1

_ATTR0_PASSIVE = 0x00000040
_ATTR3_SUPPRESS_CASTER_PROCS = 0x00010000

# MOD_RATING mask CR_HASTE_MELEE | CR_HASTE_RANGED | CR_HASTE_SPELL (Thunderous Bellow 218564's): on the level 60
# secondary curve, so each tier's copy takes the secondary-curve ratio.
_HASTE_RATING_MASK = (1 << 17) | (1 << 18) | (1 << 19)

# spell_proc (SpellMgr.h)
_PROC_FLAG_DONE_SPELL_NONE_DMG_CLASS_POS = 0x00000400
_PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_POS = 0x00004000
_PROC_SPELL_TYPE_HEAL = 0x2
_PROC_SPELL_TYPE_NO_DMG_HEAL = 0x4
_PROC_SPELL_PHASE_HIT = 0x2
_PROC_HIT_NORMAL_OR_CRITICAL = 0x1 | 0x2

# "Your helpful spells": landed positive magic and none class spells (0x4400; periodic ticks are not in the flags), a
# heal or a spell that neither heals nor damages (a buff, a shield, a heal over time's application).
_HELPFUL_SPELLS = _PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_POS | _PROC_FLAG_DONE_SPELL_NONE_DMG_CLASS_POS
_HELPFUL_TYPES = _PROC_SPELL_TYPE_HEAL | _PROC_SPELL_TYPE_NO_DMG_HEAL

# Stock looks and icons, read from Spell.dbc by spell (none checked in game yet).
_SV_MIND_QUICKENING = 4370      # Mind Quickening 23723 (the Mind Quickening Gem's Use)
_ICON_BLOOD_FURY = 1662         # Blood Fury 20572
_ICON_BLOOD_LINK = 3224         # Blood Link 72202 (an orb of blood)

# Shard of the Blood Filled Orb
_SHARD_CHANCE = 15.0
_SHARD_ICD_MS = 40000
_QUICKENING_MS = 10000
_QUICKENING_HASTE_RATING = 60   # 6% at level 60 (10 rating a percent)


def _raw(desc: str = '', aura_desc: str = '', spell_level: int = 0, **more) -> dict:
    return {'SpellClassSet': 0, 'EquippedItemClass': -1, 'SpellLevel': spell_level, 'CastingTimeIndex': 1,
            'Description_Lang_enUS': desc, 'AuraDescription_Lang_enUS': aura_desc, **_TEXT_MASKS, **more}


# =====================================================================================================================
# Jergosh the Invoker

# --- Shard of the Blood Filled Orb (trinket, Equip) ------------------------------------------------------------------

orbs_quickening_213509 = spell(
    id=213509, name="Orb's Quickening", school=School.SHADOW, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=_QUICKENING_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_RATING,
                    base_points=_QUICKENING_HASTE_RATING - 1, misc_value=_HASTE_RATING_MASK,
                    implicit_target_a=_TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_BLOOD_FURY,
    notes='Ragefire Chasm list, Shard of the Blood Filled Orb: the buff, cast by the wearer on itself (triggered by '
          '213508; TARGET_UNIT_CASTER, so the ally the helpful spell landed on is not its target). 10 s, Haste rating '
          '+60 (MOD_RATING, the stock melee + ranged + spell haste mask 917504; BasePoints 59 + DieSides 1; 6% at '
          'level 60), no stacks: a new one refreshes it (the 40 s internal cooldown is longer than the buff). Spell '
          'haste: it shortens casts and every GCD (Systems.md section 3). MOD_RATING on haste rides the secondary '
          'curve: each tier\'s copy takes the secondary-curve ratio. Visible, not passive. SUPPRESS_CASTER_PROCS. '
          'Look: stock Mind Quickening SV 4370, Blood Fury icon 1662.',
    raw_overrides=_raw('Increases your haste rating by $s1 for $d.', 'Haste rating increased by $s1.', spell_level=1,
                       SpellVisualID_1=_SV_MIND_QUICKENING, AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS),
)

shard_of_the_blood_filled_orb_213508 = spell(
    id=213508, name='Shard of the Blood Filled Orb', school=School.SHADOW, attributes=_ATTR0_PASSIVE,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PROC_TRIGGER_SPELL,
                    trigger_spell=orbs_quickening_213509.id, implicit_target_a=_TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_BLOOD_LINK,
    notes='Ragefire Chasm list, Shard of the Blood Filled Orb (Jergosh the Invoker, trinket, Spirit), the Equip '
          '(healer trinket effects, user pick A): a passive PROC_TRIGGER_SPELL aura that casts 213509 on the wearer. '
          'spell_proc: landed helpful magic and none class spells (0x4400; periodic ticks are not in the flags), heal '
          'or no-heal type (a buff, a shield or a heal over time\'s application lands with no heal), hit phase, '
          'normal or critical, 15%, 40 s internal cooldown (about one buff every 50 s at 0.65 helpful casts a '
          'second: module docstring). Triggered spells never roll (no TRIGGERED_CAN_PROC). '
          'spell_rfc_item_shard_of_the_blood_filled_orb: the wearer\'s own spell (not an item\'s), its target alive '
          'and friendly (the wearer included: "your helpful spells", user 2026-12-09); one roll per cast (an area '
          'heal or a group buff rolls for its first target). Item auras get no Proc Chance. scale="budget": the copy '
          'carries its own buff and proc row.',
    raw_overrides=_raw('Your helpful spells have a $h% chance to grant you $213509s1 haste rating for $213509d.',
                       ProcTypeMask=_HELPFUL_SPELLS, ProcChance=int(_SHARD_CHANCE)),
)
procs_on(shard_of_the_blood_filled_orb_213508, proc_flags=_HELPFUL_SPELLS, spell_type_mask=_HELPFUL_TYPES,
         spell_phase_mask=_PROC_SPELL_PHASE_HIT, hit_mask=_PROC_HIT_NORMAL_OR_CRITICAL, chance=_SHARD_CHANCE,
         cooldown_ms=_SHARD_ICD_MS)
scripted_by(shard_of_the_blood_filled_orb_213508, 'spell_rfc_item_shard_of_the_blood_filled_orb')
