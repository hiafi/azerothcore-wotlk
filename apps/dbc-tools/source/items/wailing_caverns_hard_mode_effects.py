"""
The Wailing Caverns hard mode item effects (the Wailing Caverns gear stage, WCG-HM; HANDOFF section 4.3; designer
text: docs/dungeons/wailing-caverns-rework.md ## Loot, "Hard mode: Mutanus the Devourer, Wake Him All at Once",
approved, ruling 64): Fragment of Nightmare, The Devourer's Maw and Waking Light. The items are
wailing_caverns_hard_mode.py; the list effects are wailing_caverns_effects.py (WCG-FX) and the set bonuses
wailing_caverns_sets.py (WCG-SETS).

Every damage and heal number is potency (user rule: everything on potency), so nothing in the scripts sizes a hit. An
effect whose number grows with the item level is `scale="budget"` on its item: every tier above the hard mode ladder's
71 carries its own copies (lib/item_spell_copies.py) of the item spell and of every spell it reaches (a `$<id>` token
or a `pot_text()` in its text), and the scripts cast their tier's copy (ItemSpellCopies::Resolve). A percent, a
radius, a duration or a cooldown never grows (G9 A): Fed's 2% a stack is the same on every tier. Waking Light carries
no number that grows, so it is one spell for every tier (no copies; two tiers share one cooldown). The scripts are
modules/mod-dungeon-bosses src/WailingCaverns/wailing_caverns_hard_mode_items.cpp (ids mirrored in
WailingCavernsHardModeItemsLogic.h). No creature: the fragment is a ground look (a dynobject), so creature 301361
stays spare (G10 A).

Ids: the `wailing_caverns_items` reservation 218560-218659 (source/ids.yaml); the hard mode items take 218605-218634,
this file 218605-218611.

  218605  Fragment of Nightmare    Equip: a passive DUMMY proc aura. Landed harmful magic and none class spells (no
                                   periodic tick), damage type, 20%, 10 sec internal cooldown.
                                   spell_wc_item_fragment_of_nightmare: one roll per cast, the target alive,
                                   attackable, in combat, not under a breakable crowd control, never player side; then
                                   the tier's 218606 at the target's feet (the spot at the proc, it never follows),
                                   and the tier's 218607 at that spot $218606d later on the wearer's event queue.
                                   Scaled (budget).
  218606  Fragment of Nightmare    the torn fragment's look: a 3 sec ground aura at the spot (PERSISTENT_AREA_AURA
                                   DUMMY, radius 6 yd). Its duration IS the delay the burst waits.
                                   spell_wc_item_fragment_of_nightmare_look admits no unit (a look only).
  218607  Nightmare Burst          Shadow, spell power potency 90 (direct, T 1.5 sec), every enemy within 6 yd of the
                                   spot; spell_wc_item_nightmare_burst keeps enemies alive, in combat, not under a
                                   breakable crowd control, never player side and in sight of the spot.
                                   IGNORE_LINE_OF_SIGHT (the script checks the spot's sight), castable while dead.
  218608  The Devourer's Maw       Equip: a passive DUMMY proc aura. Landed melee swings and abilities, 25%, 5 sec
                                   internal cooldown. spell_wc_item_devourers_maw: one roll per cast, never on a player
                                   side victim; then the tier's 218609 and 218610 on the wearer. Scaled (budget).
  218609  Devour                   the heal on the wearer: attack power potency 18 (heal, T 1.5 sec), DefenseType
                                   MAGIC (the attack power coefficient applies; it crits with spell crit).
  218610  Fed                      10 sec on the wearer: +2% damage done a stack (MOD_DAMAGE_PERCENT_DONE, every
                                   school), up to 3 stacks (CumulativeAura 3); a new stack refreshes the duration (the
                                   engine's own stacking). 2% on every tier (G9 A).
  218611  Waking Light             Use (3 min, off the GCD): on a friendly unit within 40 yd (the wearer and pets
                                   included), one DISPEL effect with DISPEL_ALL (Magic, Curse, Disease and Poison,
                                   ruling 64), count 100 (every dispellable harmful effect it finds); undispellable
                                   effects stay (the engine's rules). Refused with "Nothing to dispel" on a clean
                                   target, so the cooldown is never wasted. Pure data, one spell for every tier.
  218612-218634  spare

**Sizing** (the Zul'Gurub hard mode method, G-1 C, as Dire Maul's): an effect is worth HARD_MODE_EFFECT_BUDGET (1.5)
times the stat budget the 0.7 effect discount took off its item: 0.3 x the 71 Epic item's full stat points (79.66 x
the slot multiplier, 0.5625 for a trinket, a one-hander and a neck) x 0.1% of output a point, of 2,700 DPS or 4,000
HPS, at 1,160 spell power and 2,500 attack power, level 60; landed weapon hits 1.3 a sec, damaging spells 2/3 a sec.
So about 54 DPS or 81 HPS on these slots. Fragment of Nightmare: one burst every 17.5 sec (10 sec cooldown, then 7.5
sec at 20% of 2/3 casts a sec) of about 980 on one target, about 56 DPS (more in a pack). The Devourer's Maw: one
Devour every 8.1 sec (5 sec cooldown, then 3.1 sec at 25% of 1.3 hits a sec), about 320 healing, about 40 HPS (half
the heal budget), with Fed (G11 A, a percent, not sized) at 2.3 stacks on average (4.5% more damage, 92% uptime). The
numbers are in the STAGE-WCG-HM report; lib/test_wailing_caverns_hard_mode_items.py recomputes them from the data.
Waking Light grows nothing (a dispel and a cooldown), so it is not sized by budget.

Rules (HANDOFF section 4): damage reaches enemies already in combat only, never one under a crowd control damage
breaks, never a player side unit; a cast rolls once (the scripts' CastStamp guard); every payout carries
SUPPRESS_CASTER_PROCS (and NO_REFLECTION where it hits an enemy), so none feeds a proc; item auras get no Proc Chance.
Nothing is cast inside an engine callback: the burst waits on the wearer's own event queue, which rechecks the map.
None of the looks were checked in game.
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.registry import pot_text, procs_on, scripted_by, spell

_TEXT_MASKS = {
    'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '',
    'Description_Lang_Mask': 16712190, 'AuraDescription_Lang_Mask': 16712190,
}

# Implicit targets (SharedDefines.h Targets)
_TARGET_UNIT_CASTER = 1
_TARGET_UNIT_DEST_AREA_ENEMY = 16
_TARGET_UNIT_TARGET_ALLY = 21
_TARGET_DEST_DYNOBJ_ENEMY = 28
_TARGET_DEST_DEST = 87

_ATTR0_PASSIVE = 0x00000040
_ATTR0_ALLOW_CAST_WHILE_DEAD = 0x00800000
_ATTR1_NO_REFLECTION = 0x00000080
_ATTR2_IGNORE_LINE_OF_SIGHT = 0x00000004
_ATTR3_SUPPRESS_CASTER_PROCS = 0x00010000
_ATTR4_NO_CAST_LOG = 0x00000001
_ATTR5_NO_CASTER_AURA_ICON = 0x08000000

_DMG_CLASS_MAGIC = 1
_SCHOOL_MASK_ALL = 127
_DISPEL_ALL = 7                 # DispelType DISPEL_ALL: Magic, Curse, Disease and Poison (SpellInfo::GetDispelMask)

# spell_proc (SpellMgr.h)
_PROC_FLAG_DONE_MELEE_AUTO_ATTACK = 0x00000004
_PROC_FLAG_DONE_SPELL_MELEE_DMG_CLASS = 0x00000010
_PROC_FLAG_DONE_SPELL_NONE_DMG_CLASS_NEG = 0x00001000
_PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG = 0x00010000
_PROC_SPELL_TYPE_DAMAGE = 0x1
_PROC_SPELL_PHASE_HIT = 0x2
_PROC_HIT_NORMAL_OR_CRITICAL = 0x1 | 0x2

# Landed melee swings and abilities, either hand (0x14).
_MELEE_HITS = _PROC_FLAG_DONE_MELEE_AUTO_ATTACK | _PROC_FLAG_DONE_SPELL_MELEE_DMG_CLASS
# Landed harmful magic and none class spells, no periodic tick (0x11000; the Eye of Immol'thar's mask).
_HARMFUL_SPELLS = _PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG | _PROC_FLAG_DONE_SPELL_NONE_DMG_CLASS_NEG

# Stock looks and icons, read from Spell.dbc by spell (none checked in game yet).
_SV_DEATH_AND_DECAY = 9735      # Death and Decay 43265: a dark ground aura (the torn fragment)
_SV_SHADOWFURY = 7732           # Shadowfury 30283: a shadow burst on the ground at a spot
_ICON_SHADOWFURY = 1988         # Shadowfury 30283
_SV_DEVOUR_MAGIC_HEAL = 5363    # Devour Magic Effect 19658: the felhunter's devouring heal
_ICON_DEVOUR_MAGIC = 47         # Devour Magic 19505
_ICON_WELL_FED = 59             # Well Fed 19705 (Fed)
_SV_CLEANSE = 337               # Cleanse 4987: a cleansing light on the ally
_ICON_CLEANSE = 321             # Cleanse 4987

_PROC_PAYOUT_MS = 1500          # an off-GCD payout's time basis (the Deadmines items' precedent)

# G-1 C (Zul'Gurub, user 2026-12-03): every hard mode effect is worth 1.5 times the stat budget its 0.7 discount
# removed (module docstring, Sizing).
HARD_MODE_EFFECT_BUDGET = 1.5

# Fragment of Nightmare (G10 A)
_FRAGMENT_CHANCE, _FRAGMENT_ICD_MS = 20.0, 10000   # the cooldown also keeps one fragment out at a time
_FRAGMENT_MS = 3000             # the doc: "it bursts after 3 sec"
_FRAGMENT_RADIUS = 6.0          # the doc: "enemies in combat within 6 yd"
_BURST_POTENCY = 90.0
# The Devourer's Maw (G11 A)
_MAW_CHANCE, _MAW_ICD_MS = 25.0, 5000
_DEVOUR_POTENCY = 18.0
_FED_MS = 10000                 # the doc: "raising your damage for 10 sec"
_FED_PCT = 2                    # G11 A: +2% damage done a stack
_FED_STACKS = 3                 # the doc: "stacking 3 times"
# Waking Light (G12 A)
_WAKE_COOLDOWN_MS = 180000      # the doc: "3 min cooldown"
_WAKE_RANGE = 40.0
_WAKE_COUNT = 100               # dispels a cast may make: more than any unit carries, so it clears all it can


def _raw(desc: str = '', aura_desc: str = '', spell_level: int = 0, **more) -> dict:
    return {'SpellClassSet': 0, 'EquippedItemClass': -1, 'SpellLevel': spell_level, 'CastingTimeIndex': 1,
            'Description_Lang_enUS': desc, 'AuraDescription_Lang_enUS': aura_desc, **_TEXT_MASKS, **more}


def _dummy(amount: int, **more) -> Effect:
    """A DUMMY aura on the caster whose amount is `amount` (BasePoints + the 1 of the die)."""
    return Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=amount - 1,
                  implicit_target_a=_TARGET_UNIT_CASTER, **more)


def _equip_aura(spell_id: int, name: str, school: int, desc: str, icon: int, notes: str, *, proc_type_mask: int,
                proc_chance: int) -> object:
    """A passive Equip aura on the wearer (an item's equip spell) with one DUMMY effect, no number."""
    return spell(
        id=spell_id, name=name, school=school, attributes=_ATTR0_PASSIVE, cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=-1,
        effects=[_dummy(1)], spell_icon_id=icon, notes=notes,
        raw_overrides=_raw(desc, ProcTypeMask=proc_type_mask, ProcChance=proc_chance),
    )


# =====================================================================================================================
# Hard mode: Mutanus the Devourer, Wake Him All at Once

# --- Fragment of Nightmare (trinket, Equip) --------------------------------------------------------------------------

nightmare_burst_218607 = spell(
    id=218607, name='Nightmare Burst', school=School.SHADOW, attributes=_ATTR0_ALLOW_CAST_WHILE_DEAD, cast_time_ms=0,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, sp_potency=_BURST_POTENCY, potency_kind='direct',
                    time_basis_ms=_PROC_PAYOUT_MS, implicit_target_a=_TARGET_DEST_DEST,
                    implicit_target_b=_TARGET_UNIT_DEST_AREA_ENEMY, radius_yards=_FRAGMENT_RADIUS)],
    spell_icon_id=_ICON_SHADOWFURY,
    notes='Wailing Caverns hard mode, Fragment of Nightmare: the burst, cast by the wearer (triggered, at the '
          'fragment\'s spot) from spell_wc_item_fragment_of_nightmare on the wearer\'s event queue, $218606d after the '
          'proc. Shadow, every enemy within 6 yd of the spot (TARGET_DEST_DEST / TARGET_UNIT_DEST_AREA_ENEMY), '
          'uncapped; spell_wc_item_nightmare_burst keeps only enemies alive, attackable, in combat, not under a crowd '
          'control damage breaks, never a player or a unit a player controls, and in sight of the spot (the burst is '
          'IGNORE_LINE_OF_SIGHT, so the wearer\'s own sight never decides; Stockade m1). Spell power potency 90, T 1.5 '
          's (an off-GCD payout): about 980 a target at 1,160 spell power, level 60. DefenseType MAGIC (spell crit, no '
          'armor). ALLOW_CAST_WHILE_DEAD: a fragment torn before the wearer died still bursts (the Thandol Blast '
          'precedent); its target dying changes nothing (the spot was kept at the proc). NO_REFLECTION, '
          'SUPPRESS_CASTER_PROCS. Look: stock Shadowfury SV 7732 (a shadow burst on the ground), icon 1988.',
    raw_overrides=_raw('Deals {pot1} Shadow damage to all enemies in combat within $a1 yd.', spell_level=1,
                       DefenseType=_DMG_CLASS_MAGIC, SpellVisualID_1=_SV_SHADOWFURY,
                       AttributesEx=_ATTR1_NO_REFLECTION, AttributesEx2=_ATTR2_IGNORE_LINE_OF_SIGHT,
                       AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS),
)
scripted_by(nightmare_burst_218607, 'spell_wc_item_nightmare_burst')

fragment_look_218606 = spell(
    id=218606, name='Fragment of Nightmare', school=School.SHADOW, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=_FRAGMENT_MS,
    effects=[Effect(type=EffectType.PERSISTENT_AREA_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=_TARGET_DEST_DEST, implicit_target_b=_TARGET_DEST_DYNOBJ_ENEMY,
                    radius_yards=_FRAGMENT_RADIUS)],
    spell_icon_id=_ICON_SHADOWFURY,
    notes='Wailing Caverns hard mode, Fragment of Nightmare: the torn fragment\'s look, cast by the wearer (triggered) '
          'from spell_wc_item_fragment_of_nightmare at the target\'s feet when the proc lands (G10 A: no creature, '
          'so 301361 stays spare). A 3 s ground aura (PERSISTENT_AREA_AURA DUMMY, TARGET_DEST_DEST / '
          'TARGET_DEST_DYNOBJ_ENEMY, the Smoke Bomb 216507 shape), radius 6 yd = the burst\'s circle. Its duration IS '
          'the wait: the script schedules the burst this spell\'s duration after the proc. '
          'spell_wc_item_fragment_of_nightmare_look admits no unit (DoCheckAreaTarget false; Stockade n5: a look marks '
          'nobody). The caster aura icon is hidden. The dynobject goes when the wearer leaves the map (the burst then '
          'stays home too); it stays through the wearer\'s death. Look: stock Death and Decay 43265 (SV 9735, a dark '
          'ground aura).',
    raw_overrides=_raw(spell_level=1, SpellVisualID_1=_SV_DEATH_AND_DECAY, AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS,
                       AttributesEx4=_ATTR4_NO_CAST_LOG, AttributesEx5=_ATTR5_NO_CASTER_AURA_ICON),
)
scripted_by(fragment_look_218606, 'spell_wc_item_fragment_of_nightmare_look')

fragment_of_nightmare_218605 = _equip_aura(
    218605, 'Fragment of Nightmare', School.SHADOW,
    'Your damaging spells have a chance to tear a fragment of nightmare loose at the target\'s feet. After $218606d it '
    'bursts, dealing ' + pot_text(nightmare_burst_218607) + ' Shadow damage to all enemies in combat within '
    '$218607a1 yd.',
    _ICON_SHADOWFURY,
    'Wailing Caverns hard mode, Fragment of Nightmare (Mutanus the Devourer, Wake Him All at Once, trinket), the '
    'Equip: a passive aura with a proc (G10 A). Effect 1 DUMMY, no number. spell_proc: landed harmful magic and none '
    'class spells (0x11000, no periodic tick), damage type, hit phase, normal or critical, 20%, 10 s internal cooldown '
    '(longer than the 3 s fragment, so one is out at a time): at 2/3 damaging casts a second, one burst every 17.5 s. '
    'spell_wc_item_fragment_of_nightmare: one roll per cast (a multi-target spell tears one fragment), the target '
    'alive, attackable, in combat, not under a crowd control damage breaks and never player side; then the tier\'s '
    '218606 at the target\'s position at the proc (it never follows the target) and, on the wearer\'s event queue '
    '218606\'s duration later, the tier\'s 218607 at that spot, if the wearer is still in the world on that map '
    'instance (alive or dead; the target\'s death changes nothing). Item auras get no Proc Chance. scale="budget": '
    'each tier above 71 carries its own aura, look and burst.',
    proc_type_mask=_HARMFUL_SPELLS, proc_chance=int(_FRAGMENT_CHANCE),
)
procs_on(fragment_of_nightmare_218605, proc_flags=_HARMFUL_SPELLS, spell_type_mask=_PROC_SPELL_TYPE_DAMAGE,
         spell_phase_mask=_PROC_SPELL_PHASE_HIT, hit_mask=_PROC_HIT_NORMAL_OR_CRITICAL, chance=_FRAGMENT_CHANCE,
         cooldown_ms=_FRAGMENT_ICD_MS)
scripted_by(fragment_of_nightmare_218605, 'spell_wc_item_fragment_of_nightmare')

# --- The Devourer's Maw (one-hand sword, Equip) ----------------------------------------------------------------------

devour_218609 = spell(
    id=218609, name='Devour', school=School.SHADOW, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=0,
    effects=[Effect(type=EffectType.HEAL, ap_potency=_DEVOUR_POTENCY, potency_kind='heal',
                    time_basis_ms=_PROC_PAYOUT_MS, implicit_target_a=_TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_DEVOUR_MAGIC,
    notes='Wailing Caverns hard mode, The Devourer\'s Maw: the heal on the wearer, cast by the wearer (triggered) from '
          'spell_wc_item_devourers_maw. Attack power potency 18 (heal, T 1.5 s; about 320 at 2,500 attack power, '
          'level 60): one Devour every 8.1 s is about 40 HPS, half the G-1 C heal budget on a one-hander (Fed is the '
          'other half). DefenseType MAGIC so SpellHealingBonusDone adds the attack power coefficient (the Garrison '
          'Bulwark 212015 precedent); a real heal that crits with the wearer\'s spell crit. SUPPRESS_CASTER_PROCS. '
          'Look: stock Devour Magic Effect 19658 (SV 5363, the felhunter\'s devouring heal), icon 47.',
    raw_overrides=_raw('Heals you for {pot1}.', spell_level=1, DefenseType=_DMG_CLASS_MAGIC,
                       SpellVisualID_1=_SV_DEVOUR_MAGIC_HEAL, AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS),
)

fed_218610 = spell(
    id=218610, name='Fed', school=School.NORMAL, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=_FED_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_DONE, base_points=_FED_PCT - 1,
                    misc_value=_SCHOOL_MASK_ALL, implicit_target_a=_TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_WELL_FED,
    notes='Wailing Caverns hard mode, The Devourer\'s Maw: Fed, cast by the wearer (triggered) on itself from '
          'spell_wc_item_devourers_maw with each Devour. 10 s, +2% damage done a stack in every school '
          '(MOD_DAMAGE_PERCENT_DONE, BasePoints 1 + DieSides 1, misc 127), up to 3 stacks (CumulativeAura 3, 6%): a '
          'new cast by the same wearer adds a stack and refreshes the duration, at 3 too (Aura::ModStackAmount). A '
          'percent: 2% on every tier (G9 A; the copy keeps it). Percent damage-done auras multiply with the wearer\'s '
          'others (Systems.md section 7), so Fed is its own multiplier, not added to a talent\'s. A visible positive '
          'buff (cancelable). SUPPRESS_CASTER_PROCS. Look: the stock Well Fed icon 59, no visual.',
    raw_overrides=_raw('Increases damage done by $s1% for $d. Stacks up to $u times.',
                       'Damage done increased by $s1% per stack.', spell_level=1, CumulativeAura=_FED_STACKS,
                       AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS),
)

devourers_maw_218608 = _equip_aura(
    218608, "The Devourer's Maw", School.SHADOW,
    'Your melee hits have a chance to Devour, healing you for ' + pot_text(devour_218609) + ' and making you Fed: '
    'your damage done is increased by $218610s1% for $218610d, stacking up to $218610u times.',
    _ICON_DEVOUR_MAGIC,
    'Wailing Caverns hard mode, The Devourer\'s Maw (Mutanus the Devourer, Wake Him All at Once, one-hand sword), the '
    'Equip: a passive aura with a proc (G11 A). Effect 1 DUMMY, no number. spell_proc: landed melee swings and '
    'abilities (0x14, either hand), damage type, hit phase, normal or critical, 25%, 5 s internal cooldown: at 1.3 '
    'landed hits a second, one Devour every 8.1 s, so Fed (10 s) averages 2.3 stacks at 92% uptime. '
    'spell_wc_item_devourers_maw: one roll per cast (a cleave rolls once), the wearer alive, the victim never a '
    'player or a unit a player controls (a PvE item: no Fed in duels); then the tier\'s 218609 and the tier\'s 218610 '
    'on the wearer. Item auras get no Proc Chance. scale="budget": each tier above 71 carries its own aura, Devour '
    'and Fed (Fed\'s 2% stays).',
    proc_type_mask=_MELEE_HITS, proc_chance=int(_MAW_CHANCE),
)
procs_on(devourers_maw_218608, proc_flags=_MELEE_HITS, spell_type_mask=_PROC_SPELL_TYPE_DAMAGE,
         spell_phase_mask=_PROC_SPELL_PHASE_HIT, hit_mask=_PROC_HIT_NORMAL_OR_CRITICAL, chance=_MAW_CHANCE,
         cooldown_ms=_MAW_ICD_MS)
scripted_by(devourers_maw_218608, 'spell_wc_item_devourers_maw')

# --- Waking Light (neck, Use) ----------------------------------------------------------------------------------------

waking_light_218611 = spell(
    id=218611, name='Waking Light', school=School.HOLY, cast_time_ms=0, cooldown_ms=_WAKE_COOLDOWN_MS,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=_WAKE_RANGE, duration_ms=0,
    effects=[Effect(type=EffectType.DISPEL, base_points=_WAKE_COUNT - 1, misc_value=_DISPEL_ALL,
                    implicit_target_a=_TARGET_UNIT_TARGET_ALLY)],
    spell_icon_id=_ICON_CLEANSE,
    notes='Wailing Caverns hard mode, Waking Light (Mutanus the Devourer, Wake Him All at Once, neck), the Use: 3 min '
          'cooldown, off the GCD (StartRecoveryCategory and Time 0), a friendly unit within 40 yd, the wearer and pets '
          'included (TARGET_UNIT_TARGET_ALLY, G12 A). One SPELL_EFFECT_DISPEL with misc DISPEL_ALL (7: Magic, Curse, '
          'Disease and Poison alike, whatever the user\'s class, ruling 64) and count 100 (BasePoints 99 + DieSides '
          '1): every dispellable harmful effect the ally carries, one count a stack; on a friendly unit the engine '
          'takes only harmful Magic (Unit::GetDispellableAuraList). Undispellable effects stay (no dispel type, '
          'passive, 100% dispel resistance). A target with nothing to remove refuses the cast ("Nothing to dispel", '
          'Spell::CheckCast), so the 3 min is never spent for nothing. No number grows: one spell for every tier, so '
          'two tiers share one cooldown. Pure data, no script. Not one the bots press (a neck Use: the playerbots '
          '"use trinket" action reads the trinket slots only). Look: stock Cleanse 4987 (SV 337), icon 321.',
    raw_overrides=_raw('Wakes a friendly target, removing every dispellable harmful Magic, Curse, Disease and Poison '
                       'effect from it.', spell_level=1, SpellVisualID_1=_SV_CLEANSE, StartRecoveryCategory=0,
                       StartRecoveryTime=0, AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS),
)
