"""
The Uldaman list item effects that are not stock spells (dps trinket effects stage 1, 2026-12-10,
.agents/plans/dps-trinket-effects/, user pick A; dps_trinket_kit.py has the shared rules). The hard mode items are
uldaman_hard_mode_effects.py.

Ids: the `uldaman_items` reservation 214680-214719 (source/ids.yaml); 214680-214686 are uldaman_hard_mode_effects.py,
this file takes 214687-214688, 214689-214719 spare.

  214687  Directive Core          Use (2 min, off the GCD): 12 sec on the wearer, a PROC_TRIGGER_SPELL aura.
                                  spell_proc: landed melee-class abilities (0x10: never a white swing), damage or
                                  no-damage type, hit phase, normal or critical, 100%; the engine casts the tier's
                                  214688 at the enemy hit. spell_uldaman_item_directive_core: the wearer's own ability
                                  (not an item's) on an enemy a payout may reach, one strike per cast (a Cleave strikes
                                  one).
  214688  Eradicate               Arcane, base potency 80 only (rebase exempt, T 1.5 sec: about 214 at level 60 on the
                                  Heroic tier). ALWAYS_HIT, SUPPRESS_CASTER_PROCS.

**Sizing**: at about 0.8 melee abilities a second, 12 sec give about 10 strikes, about 2,140 every 2 min: about 18
damage a second, a little under the 22 the 0.7 discount took (dps_trinket_kit.py "Sizing").

The scripts are modules/mod-dungeon-bosses src/DpsTrinkets/dps_trinkets.cpp (ids mirrored in DpsTrinketsLogic.h). The
looks were not checked in game.
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.registry import pot_text, procs_on, scripted_by, spell

from source.items import dps_trinket_kit as kit

_SV_ARCANE_STRIKE = 253         # the plan's pick
_ICON_ARCANE_STRIKE = 130

_DIRECTIVE_MS = 12000
_ERADICATE_POTENCY = 80.0
_DIRECTIVE_COUNTS = kit.PROC_SPELL_TYPE_DAMAGE | kit.PROC_SPELL_TYPE_NO_DMG_HEAL

# --- Directive Core (Obsidian Sentinel, trinket, Use) ----------------------------------------------------------------

eradicate_214688 = spell(
    id=214688, name='Eradicate', school=School.ARCANE, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=kit.PAYOUT_RANGE, duration_ms=0,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_potency=_ERADICATE_POTENCY, potency_kind='direct',
                    rebase_exempt=True,  # a flat amount per item level (user rule 2026-12-10)
                    time_basis_ms=kit.PAYOUT_MS, implicit_target_a=kit.TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=_ICON_ARCANE_STRIKE,
    notes='Uldaman list, Directive Core: the strike, cast by the engine (triggered by 214687) at the enemy a melee '
          'ability hit. Arcane, base potency 80 only, rebase exempt, T 1.5 s: about 214 at level 60 on the Heroic '
          'tier; the tier copies scale it. DefenseType MAGIC, ALWAYS_HIT, NO_REFLECTION, SUPPRESS_CASTER_PROCS. '
          'Look: SV 253, icon 130.',
    raw_overrides=kit.payout_raw('Eradicates the enemy for {pot1} Arcane damage.', SpellVisualID_1=_SV_ARCANE_STRIKE),
)

directive_core_214687 = spell(
    id=214687, name='Directive Core', school=School.ARCANE, cast_time_ms=0, cooldown_ms=kit.ITEM_USE_COOLDOWN_MS,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=_DIRECTIVE_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PROC_TRIGGER_SPELL,
                    trigger_spell=eradicate_214688.id, implicit_target_a=kit.TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_ARCANE_STRIKE,
    notes='Uldaman list, Directive Core (Obsidian Sentinel, trinket), the Use (dps trinket effects, user pick A): 2 '
          'min cooldown, off the GCD, a visible 12 s buff on the wearer. PROC_TRIGGER_SPELL: spell_proc landed '
          'melee-class abilities (0x10), damage or no-damage type, hit phase, normal or critical, 100%. '
          'spell_uldaman_item_directive_core: the wearer\'s own ability, an enemy a payout may reach, one strike per '
          'cast. A positive self aura: the bots\' "use trinket" presses it. SUPPRESS_CASTER_PROCS. scale="budget": '
          'the copy carries its own Eradicate and proc row.',
    raw_overrides=kit.use_raw('Run the eradication directive for $d. Each melee ability you land also eradicates '
                              'the target for ' + pot_text(eradicate_214688) + ' Arcane damage.',
                              'Eradication directive: your melee abilities deal Arcane damage.',
                              SpellVisualID_1=_SV_ARCANE_STRIKE,
                              ProcTypeMask=kit.PROC_FLAG_DONE_SPELL_MELEE_DMG_CLASS, ProcChance=100),
)
procs_on(directive_core_214687, proc_flags=kit.PROC_FLAG_DONE_SPELL_MELEE_DMG_CLASS, spell_type_mask=_DIRECTIVE_COUNTS,
         spell_phase_mask=kit.PROC_SPELL_PHASE_HIT, hit_mask=kit.PROC_HIT_NORMAL_OR_CRITICAL, chance=100.0)
scripted_by(directive_core_214687, 'spell_uldaman_item_directive_core')
