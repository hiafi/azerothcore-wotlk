"""
Classless enchants W7, Crimson Champion: the spells (`.agents/plans/classless-fusions/classless-fusions.TANK-HEALER-
MAPPING.md` section 4, Crimson Champion (Protection Warrior or Protection Paladin x Power Word: Shield)). Ids, numbers
and definitions: `lib/mystic_enchants_w7/crimson_champion.py`. Shared pieces: `lib/mystic_enchants_kit.py`. Scripts:
`src/server/scripts/Custom/custom_enchant_crimson_champion.cpp`.

- 227720: the hidden aura of the slotted enchant. It answers the player's blocks, once per second (`kit.block_hook`);
  its removal takes the charges away.
- 227721 Crimson Champion: the Holy damage to the attacker. Magic class, so nothing blocks it and it cannot set off a
  block hook; the caster's procs are suppressed. Holy Shield's own damage (its aura 43) is a separate hit.
- 227722 Crimson Champion: the charges, a visible buff of up to 3 stacks. Nothing in the data spends it.
- 227723 Crimson Burst: the Holy damage around the player, with a `spell_threat` row.

spell_custom_crimson_champion_spender sits on Shield Slam 23922 (beside spell_warr_shield_slam) and on Shield of
Righteousness 53600 (which has no stock script).
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import kit_raw
from lib.dsl.registry import custom_attr, pot_text, scripted_by, spell
from lib.mystic_enchants_w7 import crimson_champion as P

TARGET_UNIT_SRC_AREA_ENEMY = 15
TARGET_SRC_CASTER = 22
ATTR1_NO_REFLECTION = 0x80
ATTR2_IGNORE_LINE_OF_SIGHT = 0x4        # an archer may have stepped behind a pillar since the shot
ATTR7_NO_ATTACK_MISS = 0x02000000       # never misses, but an immune or evading attacker is respected

block_damage_227721 = spell(
    id=P.SPELL_BLOCK_DAMAGE, name='Crimson Champion', school=School.HOLY, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=kit.RANGE_ANY,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, sp_potency=P.BLOCK_POTENCY, ap_potency=P.BLOCK_POTENCY,
                    potency_kind='direct', implicit_target_a=kit.TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=P.ICON_BLOCK_DAMAGE,
    notes='Classless enchants W7, Crimson Champion: the Holy damage a block deals to the attacker, cast by '
          'MysticEnchants::CrimsonChampion::OnBlock. 20% spell power plus 20% attack power [start], the shape of Holy '
          'Shield. Class set 0: no class talent reads it, Holy school modifiers and Righteous Fury do.',
    raw_overrides=kit_raw(
        'Deals {pot1} Holy damage to the attacker.', instant=True, AttributesEx=ATTR1_NO_REFLECTION,
        AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS,
        AttributesEx7=ATTR7_NO_ATTACK_MISS, DefenseType=kit.DEFENSE_MAGIC, ProcChance=101,
        SpellLevel=P.SPELL_LEVEL_BLOCK, SpellVisualID_1=P.VISUAL_BLOCK_DAMAGE),
)

crimson_burst_227723 = spell(
    id=P.SPELL_CRIMSON_BURST, name='Crimson Burst', school=School.HOLY, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, sp_potency=P.BURST_POTENCY, ap_potency=P.BURST_POTENCY,
                    potency_kind='direct', implicit_target_a=TARGET_SRC_CASTER,
                    implicit_target_b=TARGET_UNIT_SRC_AREA_ENEMY, radius_yards=float(P.BURST_RADIUS))],
    spell_icon_id=P.ICON_BURST,
    notes='Classless enchants W7, Crimson Champion: cast on the player by spell_custom_crimson_champion_spender '
          'after a Shield Slam or Shield of Righteousness that spent 3 charges, whether or not it landed. 60% '
          'spell power plus 60% attack power [start] to up to 5 enemies in combat within 8 yd (spell_custom_crimson_burst filters), '
          'twice its damage as threat [start]. Class set 0.',
    raw_overrides=kit_raw(
        f'Deals {{pot1}} Holy damage to up to {P.BURST_TARGETS} enemies in combat within $a1 yards, causing a high '
        f'amount of threat.', instant=True, AttributesEx=ATTR1_NO_REFLECTION,
        AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS, DefenseType=kit.DEFENSE_MAGIC, MaxTargets=P.BURST_TARGETS,
        ProcChance=101, SpellLevel=P.SPELL_LEVEL_BURST, SpellVisualID_1=P.VISUAL_BURST),
)
kit.threat_row(crimson_burst_227723, P.BURST_THREAT)
scripted_by(crimson_burst_227723, 'spell_custom_crimson_burst')

charge_227722 = spell(
    id=P.SPELL_CHARGE, name='Crimson Champion', school=School.HOLY, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=P.CHARGE_DURATION_S * 1000, effects=[kit.self_aura(AuraType.DUMMY, 0)], spell_icon_id=P.ICON,
    notes='Classless enchants W7, Crimson Champion: the charges, one per block (at most one per second), up to 3, '
          '30 sec (default). A DUMMY: MysticEnchants::CrimsonChampion::TrySpendCharges takes all 3. Never saved, gone '
          'on death and with the enchant aura.',
    raw_overrides=kit_raw(
        'A charge from a blocked attack.',
        f'At {P.CHARGES} charges, your next Shield Slam or Shield of Righteousness spends them for Crimson Burst.',
        instant=True, CumulativeAura=P.CHARGES, AttributesEx=kit.ATTR1_NO_THREAT,
        AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS),
)
custom_attr(charge_227722, kit.ATTR0_CU_AURA_CANNOT_BE_SAVED)

crimson_champion_227720 = kit.enchant_aura(
    P.SPELL_CRIMSON_CHAMPION_AURA, 'Crimson Champion',
    f'Your blocks deal {pot_text(block_damage_227721, variant="avg")} Holy damage to the attacker and give a charge, '
    f'up to {P.CHARGES}, once per second. Shield Slam or Shield of Righteousness spends {P.CHARGES} for Crimson Burst: '
    f'{pot_text(crimson_burst_227723, variant="avg")} Holy damage to up to {P.BURST_TARGETS} enemies in combat within '
    f'{P.BURST_RADIUS} yards, with high threat.',
    icon=P.ICON, school=School.HOLY,
    notes='Classless enchants W7, Crimson Champion: the slotted enchant aura (hidden, never saved). Answers the '
          'player\'s blocks (kit.block_hook); its removal takes the charges away.',
)
kit.block_hook(crimson_champion_227720)
scripted_by(crimson_champion_227720, 'spell_custom_crimson_champion_enchant')

for _spender in P.SPENDERS:
    scripted_by(_spender, 'spell_custom_crimson_champion_spender')
