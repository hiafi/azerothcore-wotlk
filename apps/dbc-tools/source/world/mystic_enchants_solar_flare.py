"""
Classless enchants W2, Solar Flare (Fire Mage x Balance; working name): the spells
(`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md` section 5, Fire Mage x Balance). Ids, numbers and
definitions: `lib/mystic_enchants_w2/solar_flare.py`. Shared pieces: `lib/mystic_enchants_kit.py`. Scripts:
`src/server/scripts/Custom/custom_enchant_solar_flare.cpp`.

- 226700: the hidden aura of the slotted enchant. Its spell_proc row is every direct Wrath hit (druid family, Wrath's
  class bit, phase HIT); spell_custom_solar_flare_wrath keeps Wrath 5176 (OriginalOf) and calls
  MysticEnchants::HotStreak::CountHit, crit or not. The Fire damage of clause 2 has no spell: it is
  MysticEnchants::SolarFlare::ApplySolarFire in Druid::ApplyDoneDamagePctMods.
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import School
from lib.dsl.registry import procs_on, scripted_by
from lib.mystic_enchants_w2 import solar_flare as P

FAMILY_DRUID = 7
WRATH_MASK = 0x1                    # SpellClassMask_1: Wrath 5176 (NPC ranks share it; the script keeps 5176)
PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG = 0x10000
PROC_SPELL_TYPE_DAMAGE = 1
PROC_SPELL_PHASE_HIT = 2

solar_flare_226700 = kit.enchant_aura(
    P.SPELL_SOLAR_FLARE_AURA, 'Solar Flare',
    'Your Wrath hits count toward Hot Streak, and a Wrath that does not crit clears Heating Up. Solar Eclipse also '
    'raises your Fire damage.',
    icon=P.ICON, school=School.FIRE,
    notes='Classless enchants W2, Solar Flare: the slotted enchant aura (hidden, never saved), which also procs on '
          'every direct Wrath hit for Hot Streak (clause 1). A crit or a normal hit: the talent\'s rule counts both.',
    ProcTypeMask=PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG, ProcChance=100,
)
# Druid class bit Wrath, phase HIT, damage, direct only. Triggered casts never proc (AttributesMask 0), so a copy of
# Wrath (Swarming Wrath's) does not count.
procs_on(solar_flare_226700, PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG, family_name=FAMILY_DRUID,
         family_mask=(WRATH_MASK, 0, 0), spell_type_mask=PROC_SPELL_TYPE_DAMAGE,
         spell_phase_mask=PROC_SPELL_PHASE_HIT, chance=100)
scripted_by(solar_flare_226700, 'spell_custom_solar_flare_wrath')
