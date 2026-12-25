"""
Classless enchants W1, Consumed by Fire: the spells
(`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md` section 5). Ids, numbers and definitions:
`lib/mystic_enchants_w1/consumed_by_fire.py`. Shared pieces: `lib/mystic_enchants_kit.py`. Scripts:
`src/server/scripts/Custom/custom_enchant_consumed_by_fire.cpp`.

- 226500: the hidden aura of the slotted enchant. Clause 1 (Immolate triggers Backdraft) is one `// Custom:` line in
  spell_warl_backdraft's CheckProc; clause 3 (Pyroblast refreshes Corruption) is a SpellScript on Pyroblast 11366.
- 226501: clause 2's hidden aura. Its `spell_proc` row is every direct Soul Fire hit; the script counts it toward Hot
  Streak through `MysticEnchants::HotStreak::CountHit`.
- 226502: clause 4's hidden aura. Its `spell_proc` row is a Soul Fire cast at 20%; the script casts 226503.
- 226503 Consumed by Fire: the visible buff, 8 sec. While it is up, the Backdraft charges (54274/54276/54277) are not
  spent: their CheckProc (spell_custom_consumed_by_fire_backdraft) returns false, so no charge is taken.
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import RANGE_SELF, AuraType, School
from lib.dsl.dungeon_kit import kit_raw
from lib.dsl.registry import custom_attr, procs_on, scripted_by, spell
from lib.mystic_enchants_w1 import consumed_by_fire as P

FAMILY_WARLOCK = 5
SOUL_FIRE_MASK = 0x80               # SpellClassMask_2 (dword 1): Soul Fire ranks only (Spell.dbc and spell_dbc scan)
PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG = 0x10000
PROC_SPELL_TYPE_DAMAGE = 1
PROC_SPELL_PHASE_CAST = 1
PROC_SPELL_PHASE_HIT = 2

ALL_TEXT = ' '.join((P.IMMOLATE_TEXT, P.HOT_STREAK_TEXT, P.CORRUPTION_TEXT,
                     P.keep_text(f'${P.SPELL_CONSUMED_BY_FIRE_KEEP_AURA}s1', str(P.KEEP_DURATION_S))))

consumed_by_fire_226500 = kit.enchant_aura(
    P.SPELL_CONSUMED_BY_FIRE_AURA, 'Consumed by Fire', ALL_TEXT, icon=P.ICON_SOUL_FIRE, school=School.FIRE,
    notes='Classless enchants W1, Consumed by Fire: the slotted enchant aura (hidden, never saved). Its removal '
          'takes the keep buff 226503 away.',
)
scripted_by(consumed_by_fire_226500, 'spell_custom_consumed_by_fire_enchant')

consumed_by_fire_hot_streak_226501 = kit.enchant_aura(
    P.SPELL_CONSUMED_BY_FIRE_HOT_STREAK_AURA, 'Consumed by Fire', P.HOT_STREAK_TEXT, icon=P.ICON_SOUL_FIRE,
    school=School.FIRE,
    notes='Classless enchants W1, Consumed by Fire: clause 2\'s hidden aura. Every direct Soul Fire hit, crit or not, '
          'reaches spell_custom_consumed_by_fire_hot_streak, which counts it toward Hot Streak.',
    ProcTypeMask=PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG, ProcChance=100,
)
procs_on(consumed_by_fire_hot_streak_226501, PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG, family_name=FAMILY_WARLOCK,
         family_mask=(0, SOUL_FIRE_MASK, 0), spell_type_mask=PROC_SPELL_TYPE_DAMAGE,
         spell_phase_mask=PROC_SPELL_PHASE_HIT, chance=100)
scripted_by(consumed_by_fire_hot_streak_226501, 'spell_custom_consumed_by_fire_hot_streak')

consumed_by_fire_keep_aura_226502 = kit.enchant_aura(
    P.SPELL_CONSUMED_BY_FIRE_KEEP_AURA, 'Consumed by Fire', P.keep_text('$s1', str(P.KEEP_DURATION_S)),
    effects=[kit.self_aura(AuraType.DUMMY, P.KEEP_CHANCE_PCT)], icon=P.ICON_BACKDRAFT, school=School.FIRE,
    notes='Classless enchants W1, Consumed by Fire: clause 4\'s hidden aura. EFFECT_0 shows the chance; the proc row '
          'carries it (one roll per Soul Fire cast, raised by Proc Chance like every proc). The script casts the '
          'keep buff 226503.',
    ProcTypeMask=PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG, ProcChance=P.KEEP_CHANCE_PCT,
)
procs_on(consumed_by_fire_keep_aura_226502, PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG, family_name=FAMILY_WARLOCK,
         family_mask=(0, SOUL_FIRE_MASK, 0), spell_phase_mask=PROC_SPELL_PHASE_CAST, chance=P.KEEP_CHANCE_PCT)
scripted_by(consumed_by_fire_keep_aura_226502, 'spell_custom_consumed_by_fire_keep_roll')

consumed_by_fire_keep_226503 = spell(
    id=P.SPELL_CONSUMED_BY_FIRE_KEEP, name='Consumed by Fire', school=School.FIRE, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=P.KEEP_DURATION_S * 1000, effects=[kit.self_aura(AuraType.DUMMY, 0)], spell_icon_id=P.ICON_BACKDRAFT,
    notes='Classless enchants W1, Consumed by Fire: the keep buff. While it is up, spell_custom_consumed_by_fire_'
          'backdraft makes the Backdraft charges\' CheckProc return false, so a cast keeps its charge (the cast-time '
          'and global cooldown cuts still apply). Never saved; the enchant aura\'s removal takes it away.',
    raw_overrides=kit_raw('Your Backdraft loses no charges.', 'Your Backdraft loses no charges.', instant=True,
                          AttributesEx=kit.ATTR1_NO_THREAT, AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS),
)
custom_attr(consumed_by_fire_keep_226503, kit.ATTR0_CU_AURA_CANNOT_BE_SAVED)

for _buff in P.BACKDRAFT_BUFFS:
    scripted_by(_buff, 'spell_custom_consumed_by_fire_backdraft')

scripted_by(P.PYROBLAST, 'spell_custom_consumed_by_fire_pyroblast')
