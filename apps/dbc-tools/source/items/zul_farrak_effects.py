"""
The Zul'Farrak list item effects that are not stock spells: Call of Sul'thraze, the Use on every tier of Jang'thraze
the Protector (zul_farrak.py), and Martyr's Reliquary's Use (healer trinket effects, 2026-12-09,
.agents/plans/healer-trinket-effects/, user pick A). User ruling 2026-11-25, option A: the join is tier matched. A
Jang'thraze and a Sang'thraze of the same tier make the Sul'thraze of that tier, Normal to the last empowered tier;
mixed tiers are refused and nothing is used up.

  213808  Call of Sul'thraze      the stock 11654 (look, icon, 10 sec cast, self, interrupt flags) without its Create
                                  Item effect and its reagent: one DUMMY effect on the caster. The client refuses a
                                  cast over a missing reagent entry by itself, so a reagent can only ever name one tier.
                                  spell_zf_call_of_sulthraze (modules/mod-dungeon-bosses src/ZulFarrak/
                                  sulthraze_join.cpp) finds the tier of the Jang'thraze that is used and of the
                                  Sang'thraze in item_budget_variant, uses up the Sang'thraze and makes the sword; the
                                  engine uses up Jang'thraze (the Use slot's charges -1, as stock). One spell for every
                                  tier: it carries no number.
  213809  Martyr's Reliquary      Use (2 min, off the GCD): the wearer gives up 10% of its maximum health (never
                                  below 1 health: the cost cannot kill); 15 sec on the wearer, healing done +30%
                                  (MOD_HEALING_DONE_PERCENT), 3 charges. spell_proc: landed helpful spells (magic and
                                  none class, positive; periodic ticks and triggered spells never count), 100%, a
                                  charge each. spell_zf_item_martyrs_reliquary: the health cost (effect 2's amount);
                                  a charge only for the wearer's own spell (not an item's) on a living friendly unit,
                                  the wearer included, one per cast. One spell for every tier (percents only).
  213810-213839  spare (the reservation `zul_farrak_items`, 213800-213839; 213800-213807 are
                 zul_farrak_hard_mode_effects.py)

**Martyr's Reliquary sizing** (the wailing_caverns_effects.py "Sizing" method at the Heroic tier): the effect is worth
about the stat budget the 0.7 discount took off the trinket, 0.3 x 66 x 0.5625 = about 11 stat points, about 1.1% of
output. Three helpful casts at +30% add 0.9 of an average cast every 2 min; at about 0.65 helpful casts a second that
is 0.9 / (120 x 0.65) = about 1.15% of the wearer's healing, less the charges a buff or a shield spends and the health
cost. The values are the plan's (30%, 3 spells, 15 sec, 10% health, 2 min); no tier copies (nothing in it grows with
the item level: the bonus is a share of the wearer's own healing). A heal over time cast in the window keeps the
bonus for its whole duration, past the 15 sec, so the real share is a little higher.

**How the bonus lands** (review finding 2): MOD_HEALING_DONE_PERCENT is read when a heal is computed. A direct heal
computes every target at launch (Spell::EffectHeal, LAUNCH_TARGET), before any target's hit spends a charge, so an
area direct heal gains on every target, the last charge included. A heal over time snapshots its tick at application
(AuraEffect::CalculateAmount; ticks recompute only for dynamic objects), so one cast in the window keeps +30% on every
tick even after the aura ends, and one cast before the window gains nothing. An area heal over time (Wild Growth)
computes each target at its own hit, after the first target's hit spends a charge: on the third charge the aura ends
there, and only that first target gains. Accepted as is (the last charge of three, on one spell shape); deferring the
removal by an update would fix it if it matters.

The stock spell 11654 and the items it names stay as they are. Only 9380, a second stock Jang'thraze entry that nothing
hands out, still casts it.
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.registry import procs_on, scripted_by, spell

_TARGET_UNIT_CASTER = 1
_ATTR0_DO_NOT_LOG = 0x00000100
_ATTR3_SUPPRESS_CASTER_PROCS = 0x00010000
_INTERRUPT_FLAGS = 15               # movement, pushback, interrupt, auto attack (11654)
_CAST_MS = 10000                    # cast time index 7 (11654)
_SV_CALL_OF_SULTHRAZE = 76          # 11654
_ICON_CALL_OF_SULTHRAZE = 2667      # 11654

call_of_sulthraze_213808 = spell(
    id=213808, name="Call of Sul'thraze", school=School.NORMAL, attributes=_ATTR0_DO_NOT_LOG, cast_time_ms=_CAST_MS,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=0,
    effects=[Effect(type=EffectType.DUMMY, implicit_target_a=_TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_CALL_OF_SULTHRAZE,
    notes='Zul\'Farrak, Jang\'thraze the Protector (every tier), the Use: the tier-matched join (user 2026-11-25, '
          'option A). The stock 11654 with a DUMMY instead of its Create Item and without its reagent (a reagent names '
          'one tier and the client enforces it). spell_zf_call_of_sulthraze joins it with a Sang\'thraze of the same '
          'tier into that tier\'s Sul\'thraze and refuses mixed tiers, a full bag, a second unique Sul\'thraze and a '
          'cast without the sword. The engine uses up Jang\'thraze (charges -1). Look: stock 11654 (SV 76).',
    raw_overrides={
        'SpellClassSet': 0, 'EquippedItemClass': -1, 'InterruptFlags': _INTERRUPT_FLAGS, 'ProcChance': 101,
        'SpellVisualID_1': _SV_CALL_OF_SULTHRAZE, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190,
        'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'AuraDescription_Lang_Mask': 16712190,
        'Description_Lang_enUS': "Combines Jang'thraze with a Sang'thraze of the same tier to form the mighty sword, "
                                 "Sul'thraze. Both halves are used up.",
        'AuraDescription_Lang_enUS': '',
    },
)
scripted_by(call_of_sulthraze_213808, 'spell_zf_call_of_sulthraze')

# --- Martyr's Reliquary (trinket, Use) ------------------------------------------------------------------------------

# spell_proc (SpellMgr.h): "your helpful spells", landed positive magic and none class spells (0x4400; periodic ticks
# are not in the flags), a heal or a spell that neither heals nor damages (a buff, a shield, a heal over time's
# application). User ruling 2026-12-09 (docs/Systems.md section 5); the script leaves out self-only spells (seals,
# forms, mounts: every effect on the caster only; user decision 2026-12-09, option B), so they spend no charge.
_PROC_FLAG_DONE_SPELL_NONE_DMG_CLASS_POS = 0x00000400
_PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_POS = 0x00004000
_HELPFUL_SPELLS = _PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_POS | _PROC_FLAG_DONE_SPELL_NONE_DMG_CLASS_POS
_HELPFUL_TYPES = 0x2 | 0x4                  # PROC_SPELL_TYPE_HEAL | PROC_SPELL_TYPE_NO_DMG_HEAL
_PROC_SPELL_PHASE_HIT = 0x2
_PROC_HIT_NORMAL_OR_CRITICAL = 0x1 | 0x2

_SV_DIVINE_FAVOR = 7424             # Divine Favor 20216
_ICON_BLOOD_LINK = 3224             # Blood Link 72202 (a life given)

_RELIQUARY_MS = 15000
_RELIQUARY_COOLDOWN_MS = 120000
_RELIQUARY_HEALING_PCT = 30
_RELIQUARY_HEALTH_PCT = 10
_RELIQUARY_CHARGES = 3

martyrs_reliquary_213809 = spell(
    id=213809, name="Martyr's Reliquary", school=School.HOLY, cast_time_ms=0, cooldown_ms=_RELIQUARY_COOLDOWN_MS,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=_RELIQUARY_MS,
    effects=[
        Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_HEALING_DONE_PERCENT,
               base_points=_RELIQUARY_HEALING_PCT - 1, implicit_target_a=_TARGET_UNIT_CASTER),
        Effect(type=EffectType.DUMMY, base_points=_RELIQUARY_HEALTH_PCT - 1, implicit_target_a=_TARGET_UNIT_CASTER),
    ],
    spell_icon_id=_ICON_BLOOD_LINK,
    notes='Zul\'Farrak list, Martyr\'s Reliquary (Theka the Martyr, trinket, Intellect), the Use (healer trinket '
          'effects, user pick A): 2 min cooldown, off the GCD (StartRecoveryCategory 0). Effect 1 a visible 15 s aura '
          'on the wearer, healing done +30% (MOD_HEALING_DONE_PERCENT; BasePoints 29 + DieSides 1), 3 charges; effect '
          '2 DUMMY amount 10 = the health cost in percent of maximum health. spell_zf_item_martyrs_reliquary: on the '
          'cast the wearer loses 10% of its maximum health, never more than leaves it at 1 (the cost cannot kill; no '
          'combat log line, the Life Tap way); spell_proc: landed helpful magic and none class spells (0x4400), heal '
          'or no-heal type, hit phase, normal or critical, 100%, a charge each, and the aura script passes only the '
          'wearer\'s own spell (not an item\'s, so not the Use itself) on a living friendly unit, once per cast (an '
          'area heal spends one charge). The third charge ends the aura. A direct heal gains on every target; a heal '
          'over time keeps the bonus it was applied with; on the last charge an area heal over time gains on its '
          'first target only (module docstring, "How the bonus lands"). One spell for every tier: nothing in it '
          'grows with the item level. A positive aura on the caster, so the bots\' "use trinket" action presses it. '
          'SUPPRESS_CASTER_PROCS. Look: stock Divine Favor SV 7424, Blood Link icon 3224.',
    raw_overrides={
        'SpellClassSet': 0, 'EquippedItemClass': -1, 'CastingTimeIndex': 1, 'ProcTypeMask': _HELPFUL_SPELLS,
        'ProcChance': 100, 'ProcCharges': _RELIQUARY_CHARGES, 'SpellVisualID_1': _SV_DIVINE_FAVOR,
        'StartRecoveryCategory': 0, 'StartRecoveryTime': 0, 'AttributesEx3': _ATTR3_SUPPRESS_CASTER_PROCS,
        'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '',
        'Description_Lang_Mask': 16712190, 'AuraDescription_Lang_Mask': 16712190,
        'Description_Lang_enUS': f'Give up $s2% of your maximum health to increase your healing by $s1% for your next '
                                 f'{_RELIQUARY_CHARGES} helpful spells within $d. The health cost cannot kill you.',
        'AuraDescription_Lang_enUS': 'Healing increased by $s1%.',
    },
)
procs_on(martyrs_reliquary_213809, proc_flags=_HELPFUL_SPELLS, spell_type_mask=_HELPFUL_TYPES,
         spell_phase_mask=_PROC_SPELL_PHASE_HIT, hit_mask=_PROC_HIT_NORMAL_OR_CRITICAL, chance=100.0,
         charges=_RELIQUARY_CHARGES)
scripted_by(martyrs_reliquary_213809, 'spell_zf_item_martyrs_reliquary')
