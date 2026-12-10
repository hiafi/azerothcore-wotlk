"""
The Scarlet Monastery list item effects (healer trinket effects, 2026-12-09; .agents/plans/healer-trinket-effects/,
user pick A): Whitemane's Vigil Candle's Use. The item is scarlet_monastery.py (High Inquisitor Whitemane); the hard
mode effects are scarlet_monastery_hard_mode_effects.py.

The effect is `scale="budget"` on the `vanilla_dungeon` ladder: the declared numbers are the Heroic tier's (66 Epic,
the ladder's effect reference); the Normal tier (44 Rare) and the three empowered tiers (76 / 86 / 96 Epic) carry
copies (lib/item_spell_copies.py) of the Use and its heal, the heal scaled through potency. The duration and the
cooldown stay. The script is modules/mod-dungeon-bosses src/HealerTrinkets/healer_trinkets.cpp (ids mirrored in
HealerTrinketsLogic.h).

Ids: the `scarlet_monastery_items` reservation 212000-212099 (source/ids.yaml); 212000-212023 are
scarlet_monastery_hard_mode_effects.py, this file takes 212024-212025, 212026-212099 spare.

  212024  Whitemane's Vigil  Use (3 min, off the GCD): 10 sec on a friendly unit within 40 yd (the wearer included;
                             never a dead one, the engine refuses it), SCHOOL_ABSORB every school with no amount.
                             spell_sm_item_whitemanes_vigil: the first hit that would kill the unit is absorbed
                             only in its lethal part, so the unit is left at 1 health; the vigil ends, and on the
                             unit's next update it casts the tier's 212025 on itself for the wearer. A hit that
                             would not kill, or that the unit's other absorbs would stop, passes untouched.
  212025  Vigil's Mercy      the heal: spell power potency 98 (heal, T 1.5 sec).

**Sizing** (the wailing_caverns_effects.py "Sizing" method at the Heroic tier): the effect is worth about the stat
budget the 0.7 discount took off the trinket, 0.3 x 66 x 0.5625 = about 11 stat points, about 22 a second on the
method's 2,000 output, so about 4,000 over the 3 minute cooldown. The vigil pays only when a lethal hit lands inside
its 10 sec, and the save itself is most of its worth; Vigil's Mercy heals for about 2,000 at the Heroic reference tier
(user decision 2026-12-09): potency 98 is about 2,006 at level 60 and 600 spell power (20.47 a point). Every
payout carries SUPPRESS_CASTER_PROCS. The looks were not checked in game.
"""

from lib.dsl import Effect, EffectType, AuraType, School
from lib.dsl.registry import pot_text, scripted_by, spell

_TEXT_MASKS = {
    'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '',
    'Description_Lang_Mask': 16712190, 'AuraDescription_Lang_Mask': 16712190,
}

# Implicit targets (SharedDefines.h Targets)
_TARGET_UNIT_CASTER = 1
_TARGET_UNIT_TARGET_ALLY = 21

_ATTR3_SUPPRESS_CASTER_PROCS = 0x00010000

_DMG_CLASS_MAGIC = 1
_SCHOOL_MASK_ALL = 127

# Stock looks and icons, read from Spell.dbc by spell (none checked in game yet).
_SV_DIVINE_PROTECTION = 11817   # Divine Protection 498 (a guarding light on the ally)
_SV_GREATER_HEAL = 57           # Greater Heal 2060
_ICON_GHOST = 241               # Spirit of Redemption 27827 (a watching spirit)
_ICON_DIVINE_HYMN = 3209        # Divine Hymn 64843

# A payout's time basis (the Deadmines items' precedent: an off-GCD proc payout).
_PROC_PAYOUT_MS = 1500

# Whitemane's Vigil Candle
_VIGIL_MS = 10000
_VIGIL_COOLDOWN_MS = 180000
_VIGIL_RANGE = 40.0
_MERCY_POTENCY = 98.0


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
