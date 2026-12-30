"""
Classless enchants W3, Forked Bolt (the Lightning Bolt amplifier; working name): the spells
(`.agents/plans/classless-fusions/classless-fusions.AMPLIFIERS.md` section 3c (Lightning Bolt)). Ids, numbers and
definitions: `lib/mystic_enchants_w3/amp_lightning_bolt.py`. Shared pieces: `lib/mystic_enchants_kit.py`. Scripts:
`src/server/scripts/Custom/custom_enchant_amp_lightning_bolt.cpp`.

- 227010: the hidden aura of the slotted enchant. Its `spell_proc` row is every landed harmful spell hit (family 0,
  phase HIT, normal or crit); the script takes Lightning Bolt and any spell that counts as it
  (`MysticEnchants::OriginalOf`: Energy Bolt) and forks the bolt to the nearest other enemy within 8 yards of its
  target that is a splash target (Engagement). Triggered casts never proc, so neither the fork nor a Lightning Overload
  copy forks.
- 227011 Forked Bolt: the copy. Its damage is 30% of the bolt's hit before crit (passed in effect 2's value by the
  bolt's own binding); it rolls its own crit. Family 0 and no class mask, so no Lightning Bolt proc row (Lightning
  Overload, Clearcasting, Elemental Mastery, Maelstrom Weapon, Mental Quickness) or id check matches it; it suppresses
  the caster's procs, so it feeds no engine (Echo, Arcane Thunder, Douse, combo points).
"""

from lib import mystic_enchants_data as M
from lib import mystic_enchants_kit as kit
from lib.dsl import Effect, EffectType, School
from lib.dsl.dungeon_kit import kit_raw
from lib.dsl.registry import procs_on, scripted_by, spell
from lib.mystic_enchants_w3 import amp_lightning_bolt as P

PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG = 0x10000
PROC_SPELL_TYPE_DAMAGE = 0x1
PROC_SPELL_PHASE_HIT = 0x2
PROC_HIT_NORMAL = 0x1
PROC_HIT_CRITICAL = 0x2
TARGET_UNIT_TARGET_ENEMY = 6
RANGE_ANY = 50000.0                 # script-cast on a unit up to 8 yd past the bolt's target
SPELL_LEVEL_LIGHTNING_BOLT = 1      # Lightning Bolt's
VISUAL_LIGHTNING_BOLT = 173         # Lightning Bolt 403's missile
LIGHTNING_BOLT_SPEED = 20.0         # 403's

fork_227011 = spell(
    id=P.SPELL_FORK, name='Forked Bolt', school=School.NATURE, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_ANY,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, sp_potency=P.FORK_POTENCY, potency_kind='direct',
                    implicit_target_a=TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=P.ICON,
    notes='Classless enchants W3, Forked Bolt: the copy a Lightning Bolt forks to a second enemy '
          '(spell_custom_amp_lightning_bolt_enchant). Its script sets its damage to 30% of the bolt\'s hit before '
          'crit (passed in effect 2\'s value); the potency, 30% of Lightning Bolt\'s, is only the fallback and the '
          'tooltip number. Class set 0: no Lightning Bolt proc row, modifier or id check reaches it. Suppresses the '
          'caster\'s procs. Not a helper of Lightning Bolt (OriginalOf stays its own id).',
    raw_overrides=kit_raw(
        'Forks a bolt of lightning to the enemy, dealing {pot1} Nature damage.', instant=True,
        AttributesEx=kit.ATTR1_NO_THREAT, AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS, DefenseType=1,
        ProcChance=101, Speed=LIGHTNING_BOLT_SPEED, SpellLevel=SPELL_LEVEL_LIGHTNING_BOLT,
        SpellVisualID_1=VISUAL_LIGHTNING_BOLT),
)
scripted_by(fork_227011, 'spell_custom_amp_lightning_bolt_fork')

amp_lightning_bolt_227010 = kit.enchant_aura(
    P.SPELL_AMP_LIGHTNING_BOLT_AURA, 'Forked Bolt', P.FORKED_BOLT_TEXT, icon=P.ICON, school=School.NATURE,
    notes='Classless enchants W3, Forked Bolt: the slotted enchant aura (hidden, never saved). Procs on every landed '
          'harmful spell hit; the script keeps Lightning Bolt (OriginalOf 403).',
    ProcTypeMask=PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG, ProcChance=100,
)
# Family 0: a spell that counts as Lightning Bolt may be of any family; the script checks OriginalOf. Triggered casts
# never proc (AttributesMask 0): the fork and the Lightning Overload copies 202591-202593 included.
procs_on(amp_lightning_bolt_227010, PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG, spell_type_mask=PROC_SPELL_TYPE_DAMAGE,
         spell_phase_mask=PROC_SPELL_PHASE_HIT, hit_mask=PROC_HIT_NORMAL | PROC_HIT_CRITICAL, chance=100)
scripted_by(amp_lightning_bolt_227010, 'spell_custom_amp_lightning_bolt_enchant')

# Lightning Bolt (second binding beside spell_sha_ele_spell_hooks) and every taught spell that counts as it (Energy
# Bolt, W3 WP4): notes the bolt's hit for the fork's damage. Only these ids: the Overload copies are not bound.
BOLTS = (P.LIGHTNING_BOLT,) + tuple(sorted(
    added.spell for added in M.ADDED_SPELLS if added.taught and added.original == P.LIGHTNING_BOLT))
for _bolt in BOLTS:
    scripted_by(_bolt, 'spell_custom_amp_lightning_bolt_bolt')
