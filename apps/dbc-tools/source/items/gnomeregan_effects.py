"""
The Gnomeregan list item effects (tank trinket effects, 2026-12-10; .agents/plans/tank-trinket-effects/, user pick A):
Ringside Bell's Equip, "Saved by the Bell". The item is gnomeregan.py (Crowd Pummeler 9-60); the hard mode effects are
gnomeregan_hard_mode_effects.py.

The effect is `scale="budget"` on the `vanilla_dungeon` ladder: the declared numbers are the Heroic tier's (66 Epic,
the ladder's effect reference); the Normal tier (34 Rare) and the three empowered tiers (76 / 86 / 96 Epic) carry
copies (lib/item_spell_copies.py) of the Equip and the shield, the shield's absorb scaled through potency. The
threshold, the shield's duration and the lockout stay. The script is modules/mod-dungeon-bosses
src/TankTrinkets/tank_trinkets.cpp (ids mirrored in TankTrinketsLogic.h).

Ids: the `gnomeregan_items` reservation 214240-214279 (source/ids.yaml); 214240-214247 are
gnomeregan_hard_mode_effects.py, this file takes 214248-214250, 214251-214279 spare.

  214248  Ringside Bell      Equip: a passive DUMMY aura, effect 1 amount 35 = the health threshold in percent.
                             spell_proc: any damage taken (melee, spells, periodic ticks; TRIGGERED_CAN_PROC: a boss's
                             triggered spell counts too), 100%. spell_gnomer_item_ringside_bell: the wearer alive and
                             below the threshold after the hit, and not Ringing Ears (214250); then the wearer casts the
                             tier's 214249 on itself and gets 214250.
  214249  Saved by the Bell  10 sec on the wearer: SCHOOL_ABSORB every school, base potency 100 (an absorb, no spell
                             power; rebase exempt: about 1,060 at level 60 on the Heroic tier).
  214250  Ringing Ears       60 sec on the wearer (the internal cooldown): a visible debuff marker; while it lasts the
                             bell cannot ring. One spell for every tier.

**"Drops you below 35%"**: the script fires on any hit that leaves the wearer alive below 35% health, also when the
wearer was already below it (a tank held low when the lockout ends still gets the shield). The ringing hit itself is
not absorbed: the proc runs after the damage. A killing blow never rings it.

**Other absorbs**: the shield is a plain absorb with an amount. The engine walks the wearer's absorbs in an order it
does not fix for most of them (AbsorbAuraOrderPred), so a Power Word: Shield may soak a hit before or after it; the
sum soaked is the same either way. An attacker's absorb-reduction aura shrinks it, as it does every absorb.

**Sizing** (the wailing_caverns_effects.py "Sizing" method at the Heroic tier, against the tank targets: about 750 DPS
and 80 sec survival, the tank sim boss hitting 2,250 to 2,750 before armor every 2.0 sec): the 0.7 discount takes
0.3 x 66 x 0.5625 = about 11 stat points off the trinket, about 1.1% of a tank's output. On the boss's incoming damage
(2,500 every 2 sec, about 1,250 a second before armor) that is about 14 a second, about 830 every 60 sec. The shield,
about 1,060 at level 60, is about one boss hit after armor (2,500 x about 0.45): a little above the method on purpose,
because it pays only when the tank is in danger and at most once a minute (the Undying Ember's reasoning). The base
potency is the Shard of the Phylactery's shape (a base potency absorb, rebase exempt). Every payout carries
SUPPRESS_CASTER_PROCS. The looks were not checked in game.
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.registry import pot_text, procs_on, scripted_by, spell

_TEXT_MASKS = {
    'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '',
    'Description_Lang_Mask': 16712190, 'AuraDescription_Lang_Mask': 16712190,
}

# Implicit targets (SharedDefines.h Targets)
_TARGET_UNIT_CASTER = 1

_ATTR0_PASSIVE = 0x00000040
_ATTR0_AURA_IS_DEBUFF = 0x04000000
_ATTR0_NO_IMMUNITIES = 0x20000000
_ATTR3_SUPPRESS_CASTER_PROCS = 0x00010000

_SCHOOL_MASK_ALL = 127

# spell_proc (SpellMgr.h)
_PROC_FLAG_TAKEN_DAMAGE = 0x00100000
_PROC_ATTR_TRIGGERED_CAN_PROC = 0x2

# Stock looks and icons, read from Spell.dbc by spell (none checked in game yet).
_SV_POWER_WORD_SHIELD = 784     # Power Word: Shield 17
_ICON_BESSYS_BELL = 2264        # Ring Bessy's Bell 35209 (a bell)
_ICON_BANG_GONGS = 2979         # Bang Gongs 47701 (a struck gong: the ringing in the ears)

# Ringside Bell
_BELL_THRESHOLD_PCT = 35
_SHIELD_MS = 10000
_SHIELD_POTENCY = 100.0
_RINGING_EARS_MS = 60000


def _raw(desc: str = '', aura_desc: str = '', spell_level: int = 0, **more) -> dict:
    return {'SpellClassSet': 0, 'EquippedItemClass': -1, 'SpellLevel': spell_level, 'CastingTimeIndex': 1,
            'Description_Lang_enUS': desc, 'AuraDescription_Lang_enUS': aura_desc, **_TEXT_MASKS, **more}


# =====================================================================================================================
# Crowd Pummeler 9-60

# --- Ringside Bell (trinket, Equip) ----------------------------------------------------------------------------------

ringing_ears_214250 = spell(
    id=214250, name='Ringing Ears', school=School.NORMAL, attributes=_ATTR0_AURA_IS_DEBUFF | _ATTR0_NO_IMMUNITIES,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=_RINGING_EARS_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, implicit_target_a=_TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_BANG_GONGS,
    notes='Gnomeregan list, Ringside Bell: the internal cooldown, cast by the wearer on itself (triggered) from '
          'spell_gnomer_item_ringside_bell when the bell rings. 60 s (the plan\'s), a visible DUMMY marker: while it '
          'lasts the bell cannot ring. A debuff (AURA_IS_DEBUFF), so the wearer cannot right-click it away; no dispel '
          'type, so nothing dispels it. NO_IMMUNITIES (the Undying Ember\'s Burnt Out shape): an immune wearer (Divine '
          'Shield, Ice Block) still gets it, and an immunity that purges harmful effects cannot strip it. One spell '
          'for every tier (no text names its id, so no tier copies it). SUPPRESS_CASTER_PROCS. Look: Bang Gongs icon '
          '2979.',
    raw_overrides=_raw('Your Ringside Bell cannot ring.', 'Your Ringside Bell cannot ring.', spell_level=1,
                       AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS),
)

saved_by_the_bell_214249 = spell(
    id=214249, name='Saved by the Bell', school=School.NORMAL, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=_SHIELD_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.SCHOOL_ABSORB, misc_value=_SCHOOL_MASK_ALL,
                    rebase_exempt=True,  # scales with item level, not the potency rebase (Shard of the Phylactery)
                    base_potency=_SHIELD_POTENCY, potency_kind='absorb', implicit_target_a=_TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_BESSYS_BELL,
    notes='Gnomeregan list, Ringside Bell: the shield, cast by the wearer on itself (triggered) from '
          'spell_gnomer_item_ringside_bell. 10 s, absorbs every school, base potency 100 (an absorb, no spell power, '
          'rebase exempt: about 1,060 at level 60 on the Heroic tier; the tier copies scale it). A plain absorb: it '
          'stacks with other shields and soaks in the engine\'s absorb order (module docstring). No dispel type (an '
          'enemy cannot purge it). Visible, not passive. SUPPRESS_CASTER_PROCS. Look: stock Power Word: Shield SV 784, '
          'Ring Bessy\'s Bell icon 2264.',
    raw_overrides=_raw('Absorbs {pot1} damage.', 'Absorbs {pot1} damage.', spell_level=1,
                       SpellVisualID_1=_SV_POWER_WORD_SHIELD, AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS),
)

ringside_bell_214248 = spell(
    id=214248, name='Ringside Bell', school=School.NORMAL, attributes=_ATTR0_PASSIVE, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=_BELL_THRESHOLD_PCT - 1,
                    implicit_target_a=_TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_BESSYS_BELL,
    notes='Gnomeregan list, Ringside Bell (Crowd Pummeler 9-60, trinket, no primary), the Equip (tank trinket '
          'effects, user pick A): a passive DUMMY aura, effect 1 amount 35 = the health threshold in percent '
          '(BasePoints 34 + DieSides 1; every tier: a percent). spell_proc: any damage taken (0x100000: melee, spells '
          'and periodic ticks), TRIGGERED_CAN_PROC (a boss\'s triggered spell counts), 100%, no internal cooldown in '
          'spell_proc (the lockout carries it: Ringing Ears 214250, 60 s). spell_gnomer_item_ringside_bell: the '
          'wearer alive and below 35% of its health after the hit (the proc runs after the damage; a killing blow '
          'never rings it), and no Ringing Ears; then the wearer casts the tier\'s 214249 on itself and gets 214250. '
          'Item auras get no Proc Chance. scale="budget": the copy carries its own shield.',
    raw_overrides=_raw('When a hit leaves you below $s1% health, you gain a shield that absorbs '
                       + pot_text(saved_by_the_bell_214249) + f' damage for $214249d. This cannot occur more than '
                       f'once every {_RINGING_EARS_MS // 1000} sec.', ProcTypeMask=_PROC_FLAG_TAKEN_DAMAGE,
                       ProcChance=100),
)
procs_on(ringside_bell_214248, proc_flags=_PROC_FLAG_TAKEN_DAMAGE, attributes_mask=_PROC_ATTR_TRIGGERED_CAN_PROC,
         chance=100.0)
scripted_by(ringside_bell_214248, 'spell_gnomer_item_ringside_bell')
