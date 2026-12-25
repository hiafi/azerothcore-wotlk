"""
Classless enchants W1, Warden of Demonreach: the spells
(`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md` section 4, Warden of Demonreach). Ids, numbers
and definitions: `lib/mystic_enchants_w1/warden.py`. Shared pieces: `lib/mystic_enchants_kit.py`. Scripts:
`src/server/scripts/Custom/custom_enchant_warden.cpp`.

- 226440: the hidden aura of the slotted enchant. Its apply removes Heating Up and Hot Streak; its removal takes the
  empower buffs away (spell_enchant_warden_aura).
- 226441 Arctis (Frost) and 226442 Fuego (Fire), taught: 2 sec cast, 10 sec cooldown, a hit and a DoT. Spell family 0
  and no class bits, so they count as no other spell and no mage family row reaches them.
- 226443 Empowered Arctis (granted by Fuego) and 226444 Empowered Fuego (granted by Arctis): three spell modifiers on
  the free mage bit SpellClassMask_3 0x40000000, which nothing else holds; WardenEmpowerScope points each at its own
  spell. The DoT's share of the damage bonus is added by spell_enchant_warden_bolt (the damage modifier reaches direct
  damage only).
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import AuraType, DispelType, Effect, EffectType, School, SpellModOp
from lib.dsl.dungeon_kit import kit_raw
from lib.dsl.registry import custom_attr, scripted_by, spell
from lib.mystic_enchants_w1 import warden as P

TARGET_UNIT_TARGET_ENEMY = 6
ATTR0_NOT_SHAPESHIFTED = 0x10000    # Frostbolt's and Fireball's
ATTR3_DOT_STACKING_RULE = 0x80      # one DoT per caster (census-w1 CENSUS-W1-A section 0)
DEFENSE_MAGIC = 1
FACING_FRONT = 1
INTERRUPT_CASTING = 15              # Frostbolt's and Fireball's
GCD_CATEGORY = 133
GCD_MS = 1500

ICON_ARCTIS = 189                   # Spell_Frost_ChillingBolt (not Ice Lance's 186: its triple damage is keyed on it)
ICON_FUEGO = 11                     # Spell_Fire_Fire
VISUAL_FROSTBOLT = 13               # Frostbolt 116
VISUAL_FIREBALL = 67                # Fireball 133
SPEED_FROSTBOLT = 28.0
SPEED_FIREBALL = 24.0

DOT_TICKS = P.DOT_DURATION_S // P.DOT_TICK_S


def _bolt(spell_id: int, name: str, school: School, school_name: str, icon: int, visual: int, speed: float,
          other: str):
    """Arctis or Fuego. A tick's potency is at its own 2 sec time basis and the hit's at the 2 sec cast, so the three
    ticks together are DOT_POTENCY / DIRECT_POTENCY of the hit."""
    bolt = spell(
        id=spell_id, name=name, school=school, dispel=DispelType.MAGIC, attributes=ATTR0_NOT_SHAPESHIFTED,
        cast_time_ms=P.CAST_MS, cooldown_ms=P.COOLDOWN_MS, category_cooldown_ms=0, mana_cost=0,
        mana_cost_pct=P.MANA_COST_PCT, range_yards=P.RANGE_YARDS, duration_ms=P.DOT_DURATION_S * 1000,
        effects=[
            Effect(type=EffectType.SCHOOL_DAMAGE, sp_potency=P.DIRECT_POTENCY, potency_kind='direct',
                   implicit_target_a=TARGET_UNIT_TARGET_ENEMY),
            Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DAMAGE,
                   sp_potency=P.DOT_POTENCY * P.CAST_MS / (DOT_TICKS * P.DOT_TICK_S * 1000),
                   potency_kind='periodic', amplitude=P.DOT_TICK_S * 1000,
                   implicit_target_a=TARGET_UNIT_TARGET_ENEMY),
        ],
        spell_icon_id=icon,
        notes=f'Classless enchants W1, Warden of Demonreach: taught while the enchant is on. A new {school_name} '
              'bolt that counts as no other spell: spell family 0, no class bits. 2 sec cast, 10 sec own cooldown, '
              f'{P.DIRECT_POTENCY:g} potency at once and {P.DOT_POTENCY:g} over {P.DOT_DURATION_S} sec [start]. '
              f'Its cast grants Empowered {other}; Empowered {name} raises it (spell_enchant_warden_bolt). '
              'One DoT per caster. Range, cast flags and GCD as Frostbolt and Fireball; their look.',
        raw_overrides=kit_raw(
            f'Hurls a bolt at the enemy, causing {{pot1}} {school_name} damage and an additional {{pot2.total}} '
            f'{school_name} damage over $d. Empowers your next {other} for '
            f'${P.SPELL_EMPOWERED_ARCTIS}d.',
            f'{{pot2}} {school_name} damage every $t2 sec.',
            AttributesEx3=ATTR3_DOT_STACKING_RULE, DefenseType=DEFENSE_MAGIC, FacingCasterFlags=FACING_FRONT,
            InterruptFlags=INTERRUPT_CASTING, PreventionType=1, ProcChance=101, Speed=speed,
            SpellLevel=P.SPELL_LEVEL, SpellVisualID_1=visual, StartRecoveryCategory=GCD_CATEGORY,
            StartRecoveryTime=GCD_MS),
    )
    scripted_by(bolt, 'spell_enchant_warden_bolt')
    return bolt


arctis_226441 = _bolt(P.SPELL_ARCTIS, 'Arctis', School.FROST, 'Frost', ICON_ARCTIS, VISUAL_FROSTBOLT,
                      SPEED_FROSTBOLT, 'Fuego')
fuego_226442 = _bolt(P.SPELL_FUEGO, 'Fuego', School.FIRE, 'Fire', ICON_FUEGO, VISUAL_FIREBALL, SPEED_FIREBALL,
                     'Arctis')

for _added in P.ADDED_SPELLS:
    if _added.taught:
        kit.taught_spell_rows(_added, kit.LINE_MAGE_FROST if _added.spell == P.SPELL_ARCTIS else kit.LINE_MAGE_FIRE)


def _empower(spell_id: int, name: str, school: School, icon: int):
    """The buff that raises the next `name`: three spell modifiers on the free mage bit. EFFECT_0 is the damage
    percent, which spell_enchant_warden_bolt also reads for the DoT."""
    mask = {'EffectSpellClassMaskA_3': P.EMPOWER_MASK_3, 'EffectSpellClassMaskB_3': P.EMPOWER_MASK_3,
            'EffectSpellClassMaskC_3': P.EMPOWER_MASK_3}
    buff = spell(
        id=spell_id, name=f'Empowered {name}', school=school, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
        mana_cost=0, mana_cost_pct=0, range_yards=kit.RANGE_SELF, duration_ms=P.EMPOWER_DURATION_S * 1000,
        effects=[
            kit.self_aura(AuraType.ADD_PCT_MODIFIER, P.EMPOWER_DAMAGE_PCT, misc_value=SpellModOp.DAMAGE),
            kit.self_aura(AuraType.ADD_FLAT_MODIFIER, P.EMPOWER_CRIT_PCT, misc_value=SpellModOp.CRITICAL_CHANCE),
            kit.self_aura(AuraType.ADD_PCT_MODIFIER, -P.EMPOWER_COST_PCT, misc_value=SpellModOp.COST),
        ],
        spell_icon_id=icon,
        notes=f'Classless enchants W1, Warden of Demonreach: Empowered {name}, granted by the other bolt\'s cast for '
              f'{P.EMPOWER_DURATION_S} sec [start]. Damage, critical strike chance and cost modifiers on the free '
              'mage bit SpellClassMask_3 0x40000000 (no stock or live spell holds it), so by data they match '
              f'nothing; WardenEmpowerScope (custom_enchant_warden.cpp) makes each match {name} alone. The hit '
              f'that {name} lands takes the buff away (spell_enchant_warden_bolt). Not saved.',
        raw_overrides=kit_raw(
            f'Empowers your next {name}.',
            f'Your next {name} deals $s1% more damage, has $s2% more critical strike chance and costs half the mana.',
            instant=True, SpellClassSet=P.FAMILY_MAGE, AttributesEx=kit.ATTR1_NO_THREAT,
            AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS, **mask),
    )
    custom_attr(buff, kit.ATTR0_CU_AURA_CANNOT_BE_SAVED)
    return buff


empowered_arctis_226443 = _empower(P.SPELL_EMPOWERED_ARCTIS, 'Arctis', School.FROST, ICON_ARCTIS)
empowered_fuego_226444 = _empower(P.SPELL_EMPOWERED_FUEGO, 'Fuego', School.FIRE, ICON_FUEGO)

warden_226440 = kit.enchant_aura(
    P.SPELL_WARDEN_AURA, 'Warden of Demonreach',
    'Teaches you Arctis, a Frost bolt, and Fuego, a Fire bolt. Casting either one empowers the other for '
    f'${P.SPELL_EMPOWERED_ARCTIS}d: ${P.SPELL_EMPOWERED_ARCTIS}s1% more damage, '
    f'${P.SPELL_EMPOWERED_ARCTIS}s2% more critical strike chance and half the mana cost. You cannot gain Heating Up '
    'or Hot Streak.',
    icon=ICON_ARCTIS,
    notes='Classless enchants W1, Warden of Demonreach: the slotted enchant aura (hidden, never saved). Its apply '
          'removes Heating Up and Hot Streak (slot and login); its removal takes both empower buffs away '
          '(spell_enchant_warden_aura). The Heating Up and Hot Streak block itself is in EnchantHotStreak.cpp.',
)
scripted_by(warden_226440, 'spell_enchant_warden_aura')
