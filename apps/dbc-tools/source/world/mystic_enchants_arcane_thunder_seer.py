"""
Classless enchants W3, Arcane Thunder Seer: the spells
(`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md` section 4, Arcane Thunder Seer). Ids, numbers and
definitions: `lib/mystic_enchants_w3/arcane_thunder_seer.py`. Shared pieces: `lib/mystic_enchants_kit.py`. Scripts:
`src/server/scripts/Custom/custom_enchant_arcane_thunder_seer.cpp`.

- 226740: the hidden aura of the slotted enchant. Its removal takes 226741 and 226742 away.
- 226741 Arcane Thunder: the visible Lightning Bolt / Chain Lightning bonus, up to 5 stacks for 15 sec. Each hit of an
  Arcane Missile (7268) or Shadow Missile (226322) adds a stack (clause 1). EFFECT_0 is the percent per stack; the
  bonus is applied in C++ (Unit::SpellPctDamageModsDone, EnchantArcaneThunderSeer.h DamageMultiplier) to a spell that
  is or counts as Lightning Bolt or Chain Lightning, so the overload copies, the Forked Bolt copy and every other
  spell never get it (no class mask). Its `spell_proc` row (family 0, phase CAST, not triggered) spends it on the next
  such cast; a Lightning Bolt that spends it grants a stack of 226742 (clause 2).
- 226742 Thunder Seer: the visible Arcane Missiles cut, up to 3 stacks for 20 sec. EFFECT_0 is the percent per stack.
  The channel's length and missile interval are multiplied by 1 - 15% x stacks after haste (Spell::handle_immediate,
  Spell::DoSpellHitOnUnit's channel aura and AuraEffect::CalculatePeriodic), so the cut multiplies with Missile
  Barrage's and the missile count stays 5. The channel's cast spends it. No class mask.
- Scripts on stock spells: 7268 and 226322 add Arcane Thunder stacks on a hit; 5143 and 226321 (Shadow Missiles)
  spend Thunder Seer after the cast.
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import RANGE_SELF, AuraType, School
from lib.dsl.dungeon_kit import kit_raw
from lib.dsl.registry import custom_attr, procs_on, scripted_by, spell
from lib.mystic_enchants_w3 import arcane_thunder_seer as P

PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG = 0x10000
PROC_SPELL_PHASE_CAST = 0x1
PROC_HIT_NORMAL = 0x1
PROC_HIT_CRITICAL = 0x2

arcane_thunder_226741 = spell(
    id=P.SPELL_ARCANE_THUNDER, name='Arcane Thunder', school=School.ARCANE, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=P.THUNDER_DURATION_S * 1000, effects=[kit.self_aura(AuraType.DUMMY, P.THUNDER_PCT_PER_STACK)],
    spell_icon_id=P.ICON_THUNDER,
    notes='Classless enchants W3, Arcane Thunder Seer: each Arcane Missiles hit adds a stack, up to 5. EFFECT_0 is the '
          'percent per stack the next Lightning Bolt or Chain Lightning deals more (C++, by OriginalOf; no class '
          'mask). Its proc row spends it on that cast. Not saved, removed with the enchant aura.',
    raw_overrides=kit_raw(
        'Your next Lightning Bolt or Chain Lightning deals more damage.',
        'Your next Lightning Bolt or Chain Lightning deals $s1% more damage for each stack.', instant=True,
        CumulativeAura=P.THUNDER_MAX_STACKS, AttributesEx=kit.ATTR1_NO_THREAT,
        AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS, ProcTypeMask=PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG,
        ProcChance=100),
)
custom_attr(arcane_thunder_226741, kit.ATTR0_CU_AURA_CANNOT_BE_SAVED)
# Family 0: Lightning Bolt and Chain Lightning are shaman spells and the stacks come from a mage one; the script keeps
# the casts that are or count as them (OriginalOf). The CAST phase always carries the normal-hit bit; triggered casts
# (the overload copies, Forked Bolt's copy) never proc.
procs_on(arcane_thunder_226741, PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG, spell_phase_mask=PROC_SPELL_PHASE_CAST,
         hit_mask=PROC_HIT_NORMAL | PROC_HIT_CRITICAL, chance=100)
scripted_by(arcane_thunder_226741, 'spell_custom_arcane_thunder_seer_spend')

thunder_seer_226742 = spell(
    id=P.SPELL_THUNDER_SEER, name='Thunder Seer', school=School.NATURE, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=P.SEER_DURATION_S * 1000, effects=[kit.self_aura(AuraType.DUMMY, P.SEER_CUT_PCT_PER_STACK)],
    spell_icon_id=P.ICON_SEER,
    notes='Classless enchants W3, Arcane Thunder Seer: each Lightning Bolt that spends Arcane Thunder adds a stack, up '
          'to 3. EFFECT_0 is the percent per stack the next Arcane Missiles channel is shorter, with the same missile '
          'count (C++ after haste; multiplies with Missile Barrage). The channel spends it. Not saved, removed with '
          'the enchant aura.',
    raw_overrides=kit_raw(
        'Your next Arcane Missiles channel is shorter.',
        'Your next Arcane Missiles channel is $s1% shorter for each stack, with the same number of missiles.',
        instant=True, CumulativeAura=P.SEER_MAX_STACKS, AttributesEx=kit.ATTR1_NO_THREAT,
        AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS),
)
custom_attr(thunder_seer_226742, kit.ATTR0_CU_AURA_CANNOT_BE_SAVED)

arcane_thunder_seer_226740 = kit.enchant_aura(
    P.SPELL_ARCANE_THUNDER_SEER_AURA, 'Arcane Thunder Seer',
    P.THUNDER_TEXT.replace(f'{P.THUNDER_PCT_PER_STACK}%', f'${P.SPELL_ARCANE_THUNDER}s1%') + ' ' +
    P.SEER_TEXT.replace(f'{P.SEER_CUT_PCT_PER_STACK}%', f'${P.SPELL_THUNDER_SEER}s1%'),
    icon=P.ICON, school=School.NATURE,
    notes='Classless enchants W3, Arcane Thunder Seer: the slotted enchant aura (hidden, never saved). Its removal '
          'takes Arcane Thunder and Thunder Seer away (spell_custom_arcane_thunder_seer_aura).',
)
scripted_by(arcane_thunder_seer_226740, 'spell_custom_arcane_thunder_seer_aura')

# The stock spells (second bindings beside their own scripts): the missiles build Arcane Thunder, the channels spend
# Thunder Seer.
for _spell in P.MISSILE_SPELLS:
    scripted_by(_spell, 'spell_custom_arcane_thunder_seer_missile')
for _spell in P.CHANNEL_SPELLS:
    scripted_by(_spell, 'spell_custom_arcane_thunder_seer_channel')
