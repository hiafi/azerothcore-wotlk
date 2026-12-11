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
gnomeregan_hard_mode_effects.py, this file takes 214248-214254, 214255-214279 spare.

  214248  Ringside Bell      Equip: a passive DUMMY aura, effect 1 amount 35 = the health threshold in percent.
                             spell_proc: any damage taken (melee, spells, periodic ticks; TRIGGERED_CAN_PROC: a boss's
                             triggered spell counts too), 100%. spell_gnomer_item_ringside_bell: the wearer alive and
                             below the threshold after the hit, and not Ringing Ears (214250); then the wearer casts the
                             tier's 214249 on itself and gets 214250.
  214249  Saved by the Bell  10 sec on the wearer: SCHOOL_ABSORB every school, base potency 100 (an absorb, no spell
                             power; rebase exempt: about 1,060 at level 60 on the Heroic tier).
  214250  Ringing Ears       60 sec on the wearer (the internal cooldown): a visible debuff marker; while it lasts the
                             bell cannot ring. One spell for every tier.

The caster and melee trinkets (dps trinket effects stage 1, 2026-12-10, .agents/plans/dps-trinket-effects/, user pick
A; dps_trinket_kit.py has the shared rules; scripts in src/DpsTrinkets/dps_trinkets.cpp):

  214251  Backup Drive       Use (2 min, off the GCD): 10 sec on the wearer, effect 1 DUMMY amount 15 = the share in
                             percent (scale_amount: it grows with the tier). spell_proc: landed harmful magic and none
                             class spells and periodic ticks (0x51000), damage type, 100%, TRIGGERED_CAN_PROC.
                             spell_gnomer_item_backup_drive locks the wearer's target at the start (user ruling M1 =
                             A, 2026-12-10) and records the damage of the wearer's own spells (not an item's, not a
                             payout's) on that target alone; when the 10 sec run out it casts 214252 with the share of
                             the record at that target.
  214252  Backup Replay      Arcane, the replay, sized by the script: no potency, no crit, no caster modifiers.
  214253  6000 Volt Capacitor  Equip: PROC_TRIGGER_SPELL. Landed melee swings and abilities (0x14), damage type,
                             20%, 10 sec internal cooldown; the engine casts the tier's 214254 at the enemy hit.
                             spell_gnomer_item_6000_volt_capacitor: the wearer's own hit, an enemy a payout may reach,
                             one roll per cast.
  214254  Volt Discharge     Nature chain lightning, base potency 110 only (rebase exempt: about 294 at level 60 on the
                             Heroic tier), the enemy hit and up to 2 more. spell_gnomer_item_volt_discharge drops the
                             jumps a payout may not reach.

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

from source.items import dps_trinket_kit as kit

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

_SV_ARCANE_POWER = 4370         # Arcane Power 12042 (a buff glow)
_ICON_ARCANE_ERUPTION = 1480    # Arcane Eruption 25672
_SV_ARCANE_DISCHARGE = 944      # Arcane Discharge 31472
_ICON_ARCANE_DISCHARGE = 165    # Arcane Discharge 31472
_SV_CHAIN_LIGHTNING = 36        # Chain Lightning 421 (the chain bolt)
_ICON_ELECTRIC_DISCHARGE = 320  # Electric Discharge 29151

# Ringside Bell
_BELL_THRESHOLD_PCT = 35
_SHIELD_MS = 10000
_SHIELD_POTENCY = 100.0
_RINGING_EARS_MS = 60000
# Backup Drive
_BACKUP_MS = 10000
_BACKUP_SHARE_PCT = 15          # the plan's 25% sized down to the effect budget (module docstring)
_BACKUP_RECORDS = kit.HARMFUL_SPELLS | kit.PROC_FLAG_DONE_PERIODIC      # 0x51000
# 6000 Volt Capacitor
_CAPACITOR_CHANCE = 20.0
_CAPACITOR_ICD_MS = 10000
_DISCHARGE_POTENCY = 110.0
_DISCHARGE_TARGETS = 3          # the target and up to 2 jumps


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

# =====================================================================================================================
# The caster and melee trinkets (dps trinket effects stage 1, 2026-12-10; dps_trinket_kit.py has the shared rules)

# --- Backup Drive (Techbot, trinket, Use) ----------------------------------------------------------------------------

backup_replay_214252 = spell(
    id=214252, name='Backup Replay', school=School.ARCANE, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=kit.PAYOUT_RANGE, duration_ms=0,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_points=0, implicit_target_a=kit.TARGET_UNIT_TARGET_ENEMY,
                    potency_excluded='a share of the spell damage the Backup Drive recorded, set by '
                                     'spell_gnomer_item_backup_drive (custom base points)')],
    spell_icon_id=_ICON_ARCANE_DISCHARGE,
    notes='Gnomeregan list, Backup Drive: the replay, cast by the wearer (triggered) from '
          'spell_gnomer_item_backup_drive one update after the backup ends, its amount the tier\'s share of the '
          'recorded spell damage. No potency: a share of damage that already carried the wearer\'s bonuses and crit, '
          'so one spell for every tier (no text names its id; the share is on the Use\'s copy). DefenseType 0, '
          'CANT_CRIT and IGNORE_CASTER_MODIFIERS (the Echo of the Disks 214686 precedent: stored damage takes no '
          'modifiers on release); ALWAYS_HIT (a class NONE damage spell rolls the magic hit table). NO_REFLECTION. '
          'SUPPRESS_CASTER_PROCS: the replay procs nothing and is never recorded again. Look: stock Arcane Discharge '
          '31472 (SV 944, icon 165).',
    raw_overrides=kit.raw('Replays recorded spell damage as Arcane damage.', spell_level=1,
                          DefenseType=kit.DMG_CLASS_NONE, SpellVisualID_1=_SV_ARCANE_DISCHARGE,
                          AttributesEx=kit.ATTR1_NO_REFLECTION, AttributesEx2=kit.ATTR2_CANT_CRIT,
                          AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS | kit.ATTR3_ALWAYS_HIT
                          | kit.ATTR3_IGNORE_CASTER_MODIFIERS),
)

backup_drive_214251 = spell(
    id=214251, name='Backup Drive', school=School.ARCANE, cast_time_ms=0, cooldown_ms=kit.ITEM_USE_COOLDOWN_MS,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=_BACKUP_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=_BACKUP_SHARE_PCT - 1,
                    scale_amount=True, implicit_target_a=kit.TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_ARCANE_ERUPTION,
    notes='Gnomeregan list, Backup Drive (Techbot, trinket, Intellect), the Use (dps trinket effects, user pick A): '
          '2 min cooldown, off the GCD, a visible 10 s backup on the wearer. Effect 1 DUMMY amount 15 (BasePoints 14 '
          '+ DieSides 1) = the share replayed, in percent; scale_amount, so it grows with the tier (3 / 15 / 16 / 17 '
          '/ 18). spell_proc: the wearer\'s harmful magic and none class spells and periodic ticks (0x51000), damage '
          'type, hit phase, normal or critical, 100%, TRIGGERED_CAN_PROC (a talent\'s triggered damage is the '
          'wearer\'s spell damage too). spell_gnomer_item_backup_drive (a spell and aura script pair; user ruling M1 = '
          'A, 2026-12-10): the Use is refused without a target a payout may reach (the wearer\'s selection, else its '
          'victim), and on apply that target is locked. The aura records the damage (after absorbs and resists) of '
          'the wearer\'s own magic or none class spells on the locked target alone (damage to any other unit never '
          'counts, so an AoE adds only its hits on the target); never an '
          'item\'s Use (m_CastItem) or an item payout (the script rejects SUPPRESS_CASTER_PROCS, which every item '
          'payout carries: the engine honors it for direct hits only, so a payout\'s ticks reach the script), never '
          'the replay. When the 10 s run out (not on death or a cancel) it queues the replay of 214252 on the locked '
          'target; out of range, out of sight or no longer one a payout may reach, it gets nothing. A positive self '
          'aura: the bots\' "use trinket" presses it. '
          'SUPPRESS_CASTER_PROCS. scale="budget": the copy carries its own share. Look: stock Arcane Power SV 4370, '
          'Arcane Eruption icon 1480.',
    raw_overrides=kit.use_raw(
        'Start a backup of your target for $d. When it ends, the drive replays $s1% of the spell damage you dealt '
        'to that target during it as Arcane damage to it. Only damage to that target counts. Needs an enemy target '
        'in combat.',
        'Backing up your spell damage to your target.', SpellVisualID_1=_SV_ARCANE_POWER,
        ProcTypeMask=_BACKUP_RECORDS, ProcChance=100,
    ),
)
procs_on(backup_drive_214251, proc_flags=_BACKUP_RECORDS, spell_type_mask=kit.PROC_SPELL_TYPE_DAMAGE,
         spell_phase_mask=kit.PROC_SPELL_PHASE_HIT, hit_mask=kit.PROC_HIT_NORMAL_OR_CRITICAL,
         attributes_mask=kit.PROC_ATTR_TRIGGERED_CAN_PROC, chance=100.0)
scripted_by(backup_drive_214251, 'spell_gnomer_item_backup_drive')

# --- 6000 Volt Capacitor (Electrocutioner 6000, trinket, Equip) ------------------------------------------------------

volt_discharge_214254 = spell(
    id=214254, name='Volt Discharge', school=School.NATURE, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=kit.PAYOUT_RANGE, duration_ms=0,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_potency=_DISCHARGE_POTENCY, potency_kind='direct',
                    rebase_exempt=True,  # a flat amount per item level (user rule 2026-12-10)
                    time_basis_ms=kit.PAYOUT_MS, chain_targets=_DISCHARGE_TARGETS,
                    implicit_target_a=kit.TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=_ICON_ELECTRIC_DISCHARGE,
    notes='Gnomeregan list, 6000 Volt Capacitor: the chain lightning, cast by the wearer (triggered by 214253) on the '
          'enemy its melee hit struck. Nature, base potency 110 only (no spell power or attack power coefficient), '
          'rebase exempt, T 1.5 s: about 294 on average at level 60 on the Heroic tier; the tier copies scale it. '
          'Chains to up to 2 more enemies (3 targets, 10 yd jumps), each at full damage (EffectChainAmplitude 1). '
          'spell_gnomer_item_volt_discharge drops a jump target that is not in combat, is under a crowd control '
          'damage breaks or is on a player\'s side (the engine picks the jumps first, so such a unit ends the chain '
          'there). DefenseType MAGIC, ALWAYS_HIT, NO_REFLECTION, SUPPRESS_CASTER_PROCS. Look: stock Chain Lightning '
          '421 (SV 36), Electric Discharge icon 320.',
    raw_overrides=kit.payout_raw('Discharges chain lightning at the enemy, dealing {pot1} Nature damage to it and up '
                                 'to 2 nearby enemies in combat.', SpellVisualID_1=_SV_CHAIN_LIGHTNING,
                                 EffectChainAmplitude_1=1.0),
)
scripted_by(volt_discharge_214254, 'spell_gnomer_item_volt_discharge')

volt_capacitor_214253 = kit.equip_aura(
    214253, '6000 Volt Capacitor', School.NATURE,
    [Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PROC_TRIGGER_SPELL, trigger_spell=volt_discharge_214254.id,
            implicit_target_a=kit.TARGET_UNIT_CASTER)],
    'Your melee hits have a chance to discharge chain lightning at the target, dealing '
    + pot_text(volt_discharge_214254) + ' Nature damage to it and up to 2 nearby enemies in combat. This cannot '
    f'occur more than once every {_CAPACITOR_ICD_MS // 1000} sec.',
    _ICON_ELECTRIC_DISCHARGE,
    'Gnomeregan list, 6000 Volt Capacitor (Electrocutioner 6000, trinket, Strength), the Equip (dps trinket '
    'effects, user pick A): a passive PROC_TRIGGER_SPELL aura that casts 214254 on the enemy hit. spell_proc: landed '
    'melee swings and abilities (0x14, either hand), damage type, hit phase, normal or critical, 20%, 10 s internal '
    'cooldown. spell_gnomer_item_6000_volt_capacitor: one roll per cast (a cleave rolls for its first target), the '
    'wearer\'s own hit (not an item\'s), the enemy alive, attackable, in combat, not under a breakable crowd control '
    'and not on a player\'s side. Item auras get no Proc Chance. scale="budget": the copy carries its own lightning '
    'and proc row.',
    proc_type_mask=kit.MELEE_HITS, proc_chance=int(_CAPACITOR_CHANCE),
)
procs_on(volt_capacitor_214253, proc_flags=kit.MELEE_HITS, spell_type_mask=kit.PROC_SPELL_TYPE_DAMAGE,
         spell_phase_mask=kit.PROC_SPELL_PHASE_HIT, hit_mask=kit.PROC_HIT_NORMAL_OR_CRITICAL,
         chance=_CAPACITOR_CHANCE, cooldown_ms=_CAPACITOR_ICD_MS)
scripted_by(volt_capacitor_214253, 'spell_gnomer_item_6000_volt_capacitor')
