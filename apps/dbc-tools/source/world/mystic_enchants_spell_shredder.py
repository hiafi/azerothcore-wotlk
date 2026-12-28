"""
Classless enchants W6, Spell Shredder: the spells (`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md`
section 4 batch 6, Spell Shredder). Ids, numbers and definitions: `lib/mystic_enchants_w6/spell_shredder.py`. Shared
pieces: `lib/mystic_enchants_kit.py`. Scripts: `src/server/scripts/Custom/custom_enchant_spell_shredder.cpp`.

- 227430: the hidden aura of the slotted enchant. Its `spell_proc` row fires once per harmful magic cast (family 0,
  phase CAST, after the cast passed its last check; triggered casts never proc). The script grants the Shredder of a
  Fireball, Frostbolt or Lightning Bolt cast, or of a spell that counts as one (`MysticEnchants::OriginalOf`), fresh.
  Its removal takes the three Shredders away.
- 227431 Fire Shredder, 227432 Frost Shredder, 227433 Nature Shredder: visible dummies, 20 sec [start], never saved,
  gone on death. Each is its own id, so all three can be up.
- 227434-227436 Spell Shredder (Fire, Frost, Nature): the hits a landed Mortal Strike adds for each Shredder up, 30%
  attack power plus 7.5% spell power [start] (`kit.strike_hit`: family 0, no class bit, MAGIC, always hits,
  suppresses the caster's procs; the crit is Mortal Strike's). No Rend bit, no bleed mechanic, no aura.

Binding beside the stock script on Mortal Strike 12294 (spell_warr_mortal_strike_arms stays):
spell_custom_spell_shredder_mortal_strike (AfterHit, the main target, once per cast).
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import RANGE_SELF, AuraType, School
from lib.dsl.dungeon_kit import kit_raw
from lib.dsl.registry import custom_attr, pot_text, procs_on, scripted_by, spell
from lib.mystic_enchants_w6 import spell_shredder as P

PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG = 0x10000
PROC_SPELL_PHASE_CAST = 0x1
PROC_HIT_NORMAL = 0x1
PROC_HIT_CRITICAL = 0x2

SCHOOLS = {'Fire': School.FIRE, 'Frost': School.FROST, 'Nature': School.NATURE}

_hits = {}
_buffs = {}
for _bolt, _buff_id, _hit_id, _element, _icon, _visual in P.ELEMENTS:
    _hits[_element] = kit.strike_hit(
        _hit_id, 'Spell Shredder', SCHOOLS[_element], P.SHRED_AP_POTENCY, spell_level=P.SPELL_LEVEL,
        text=f'Deals {{pot1}} {_element} damage.', icon=_icon, SpellVisualID_1=_visual,
        notes=f'Classless enchants W6, Spell Shredder: the {_element} hit a landed Mortal Strike adds while '
              f'{_element} Shredder is up. 30% attack power plus 7.5% spell power [start]; the crit is Mortal '
              f'Strike\'s. Family 0, no class bit, no bleed mechanic.',
    )
    _buffs[_element] = spell(
        id=_buff_id, name=f'{_element} Shredder', school=SCHOOLS[_element], cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
        duration_ms=P.SHREDDER_DURATION_S * 1000, effects=[kit.self_aura(AuraType.DUMMY, 0)], spell_icon_id=_icon,
        notes=f'Classless enchants W6, Spell Shredder: the buff a cast of {_element}\'s bolt (or of a spell that '
              f'counts as it) gives, {P.SHREDDER_DURATION_S} sec [start], granted fresh. A dummy; Mortal Strike reads '
              f'it. Never saved, gone on death and with the enchant aura.',
        raw_overrides=kit_raw(
            f'Your Mortal Strike also deals {_element} damage.',
            f'Your Mortal Strike also deals {_element} damage.',
            instant=True, AttributesEx=kit.ATTR1_NO_THREAT, AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS),
    )
    custom_attr(_buffs[_element], kit.ATTR0_CU_AURA_CANNOT_BE_SAVED)

fire_shred_227434, frost_shred_227435, nature_shred_227436 = _hits['Fire'], _hits['Frost'], _hits['Nature']
fire_shredder_227431, frost_shredder_227432, nature_shredder_227433 = (
    _buffs['Fire'], _buffs['Frost'], _buffs['Nature'])

spell_shredder_227430 = kit.enchant_aura(
    P.SPELL_SPELL_SHREDDER_AURA, 'Spell Shredder',
    f'Your Fireball, Frostbolt and Lightning Bolt casts each grant a Spell Shredder of their element for '
    f'{P.SHREDDER_DURATION_S} sec; all three can be up at once. Your Mortal Strike also deals '
    f'{pot_text(fire_shred_227434, variant="avg")} damage of each active element: Fire, Frost or Nature.',
    icon=P.ICON_ENCHANT, school=School.NORMAL,
    notes='Classless enchants W6, Spell Shredder: the slotted enchant aura (hidden, never saved). Its CAST-phase proc '
          'row grants the Shredders; its removal takes them away.',
    ProcTypeMask=PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG, ProcChance=100,
)
# Family 0 and no school: a spell that counts as a bolt may be of any family; the script checks OriginalOf. Phase
# CAST: once per cast, after its last check; triggered casts (Lightning Overload's copies) never proc.
procs_on(spell_shredder_227430, PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG, spell_phase_mask=PROC_SPELL_PHASE_CAST,
         hit_mask=PROC_HIT_NORMAL | PROC_HIT_CRITICAL, chance=100)
scripted_by(spell_shredder_227430, 'spell_custom_spell_shredder_enchant')

# A binding beside the stock spell_warr_mortal_strike_arms.
scripted_by(P.MORTAL_STRIKE, 'spell_custom_spell_shredder_mortal_strike')
