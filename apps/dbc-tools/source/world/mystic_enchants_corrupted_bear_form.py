"""
Classless enchants W7, Corrupted Bear Form: the spells (`.agents/plans/classless-fusions/classless-fusions.TANK-
HEALER-MAPPING.md` section 4, Corrupted Bear Form (Bear x Affliction)). Ids, numbers and definitions:
`lib/mystic_enchants_w7/corrupted_bear_form.py`. Shared pieces: `lib/mystic_enchants_kit.py`. Scripts:
`src/server/scripts/Custom/custom_enchant_corrupted_bear_form.cpp`.

- 227740: the hidden aura of the slotted enchant. Its `spell_proc` row fires on the player's landed melee auto attacks;
  the script casts the Corrupted Strike in form 8 only. It carries the bear gate.
- 227741: hidden, on only in Bear Form and Dire Bear Form (`MysticEnchants::BearGate`): 30% less Physical damage.
- 227742 Corrupted Strike: the Shadow hit, 25% attack power plus 6.25% spell power [start] (`kit.strike_hit`), twice its
  damage as threat.

Bindings beside the stock scripts on Maul 6807 (spell_dru_maul) and Mangle (Bear) 33878 (spell_dru_mangle):
spell_custom_corrupted_bear_form_ability. The Corruption it applies is the player's own 172.
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import AuraType, School
from lib.dsl.registry import pot_text, procs_on, scripted_by
from lib.mystic_enchants_w7 import corrupted_bear_form as P

PROC_FLAG_DONE_MELEE_AUTO_ATTACK = 0x4
PROC_HIT_NORMAL = 0x1
PROC_HIT_CRITICAL = 0x2
PROC_HIT_BLOCK = 0x40
PROC_HIT_ABSORB = 0x400
SCHOOL_MASK_PHYSICAL = 0x1

corrupted_strike_227742 = kit.strike_hit(
    P.SPELL_CORRUPTED_STRIKE, 'Corrupted Strike', School.SHADOW, P.STRIKE_AP_POTENCY, spell_level=P.SPELL_LEVEL,
    text='Deals {pot1} Shadow damage.', icon=P.ICON_STRIKE, SpellVisualID_1=P.VISUAL_STRIKE,
    notes='Classless enchants W7, Corrupted Bear Form: the Shadow hit a landed auto attack, Maul or Mangle (Bear) adds '
          'in form 8. 25% attack power plus 6.25% spell power [start]; the crit is the attack\'s. Family 0, no class '
          'bit, suppresses the caster\'s procs, so it never triggers itself.',
)
kit.threat_row(corrupted_strike_227742, P.STRIKE_THREAT)

# Shadow school, so the penalty below never touches the Corrupted Strike or Corruption (misc 1: Physical only). The core
# multiplies it with the form's own MOD_DAMAGE_PERCENT_DONE.
form_227741 = kit.enchant_aura(
    P.SPELL_CORRUPTED_BEAR_FORM_FORM, 'Corrupted Bear Form', 'Physical damage dealt reduced by $s1%.',
    effects=[kit.self_aura(AuraType.MOD_DAMAGE_PERCENT_DONE, P.PHYSICAL_DAMAGE_PCT, misc_value=SCHOOL_MASK_PHYSICAL)],
    icon=P.ICON,
    notes='Classless enchants W7, Corrupted Bear Form: the form aura of the bear gate (hidden, never saved), on only in '
          'Bear Form and Dire Bear Form while clause 1 is usable. MOD_DAMAGE_PERCENT_DONE -30, Physical.',
)

corrupted_bear_form_227740 = kit.enchant_aura(
    P.SPELL_CORRUPTED_BEAR_FORM_AURA, 'Corrupted Bear Form',
    f'In Bear Form and Dire Bear Form you deal {-P.PHYSICAL_DAMAGE_PCT}% less Physical damage, but your auto attacks, '
    f'Maul and Mangle (Bear) also deal {pot_text(corrupted_strike_227742, variant="avg")} Shadow damage and cause high '
    f'threat. Maul and Mangle (Bear) have a {P.CORRUPTION_CHANCE_PCT}% chance to apply your Corruption.',
    icon=P.ICON, ProcTypeMask=PROC_FLAG_DONE_MELEE_AUTO_ATTACK, ProcChance=100,
    notes='Classless enchants W7, Corrupted Bear Form: the slotted enchant aura (hidden, never saved). Its proc row sees '
          'the melee auto attacks; the script checks form 8 and the clause.',
)
kit.bear_gate(corrupted_bear_form_227740)
# Landed swings only: hits, crits, absorbed and fully blocked ones. No miss, dodge, parry or immune, and no spell flag.
procs_on(corrupted_bear_form_227740, PROC_FLAG_DONE_MELEE_AUTO_ATTACK,
         hit_mask=PROC_HIT_NORMAL | PROC_HIT_CRITICAL | PROC_HIT_BLOCK | PROC_HIT_ABSORB, chance=100)
scripted_by(corrupted_bear_form_227740, 'spell_custom_corrupted_bear_form_enchant')

# Bindings beside the stock spell_dru_maul and spell_dru_mangle.
scripted_by(P.MAUL, 'spell_custom_corrupted_bear_form_ability')
scripted_by(P.MANGLE_BEAR, 'spell_custom_corrupted_bear_form_ability')
