"""
The Dire Maul hard mode item effects (the Dire Maul gear stage; HANDOFF section 4.3; designer text:
docs/dungeons/dire-maul-rework.md ## Loot, "Hard mode lists", approved with the changes of hub ruling 117). The items
are dire_maul_hard_mode.py; the list effects are dire_maul_effects.py (FX-1) and the set bonuses dire_maul_sets.py.

DMG-HM1 declares Alzzin the Wildshaper's three (The Nightmare Grove) and Immol'thar's three (Chain Him Yourselves);
DMG-HM2 appends King Gordok's three (Da Court) below the last section, in its own id slice 217120-217139, with the same
helpers and the same layout (a section banner per boss, the payout above the item spell that names it).

Every damage and heal number is potency (user rule: everything on potency), so nothing in the scripts sizes a hit. An
effect whose number grows with the item level is `scale="budget"` on its item (dire_maul_hard_mode.py): every tier
above the hard mode ladder's 71 carries its own copies (lib/item_spell_copies.py) of the item spell and of every spell
it reaches (a `trigger_spell`, a `$<id>` token or a `pot_text()` in its texts), and the scripts cast their tier's copy
(ItemSpellCopies::Resolve). A percent, a radius, a duration or a cooldown never grows (G9 A). The scripts are
modules/mod-dungeon-bosses src/DireMaul/dire_maul_hard_mode_items.cpp (ids mirrored in DireMaulHardModeItemsLogic.h);
the Fel-ripe Seed's look is source/npcs/dire_maul/hard_mode_items.py (creature 301356).

Ids: the `dire_maul_items` reservation 217040-217159 (source/ids.yaml); HM-1 takes 217090-217119 (217090-217101
used), HM-2 217120-217139 (217120-217126 used).

  217090  Fel-ripe Seed            Use (2 min, off the GCD): 12 sec on the wearer, a PERIODIC_DUMMY every 1 sec,
                                   radius 8 yd, MaxTargets 5; effect 2 DUMMY amount 4 = the growing time (sec),
                                   effect 3 DUMMY amount 8 = the bloom's time (sec). spell_dmaul_item_fel_ripe_seed
                                   plants the look-only seed (301356) at the wearer's feet; from the 5th tick on, every
                                   tick heals the most injured group members and their pets within 8 yd of the seed
                                   and in its sight, the wearer included, at most 5 (the tier's 217091). Scaled
                                   (budget).
  217091  Fel-ripe Bloom           the heal: spell power potency 17 (heal, T 1 sec). Cast by the wearer, triggered,
                                   IGNORE_LINE_OF_SIGHT (the script checks the seed's sight).
  217092  Wildshaper's Hide        Equip: a passive DUMMY proc aura. Landed melee and ranged hits, 10%, 20 sec internal
                                   cooldown; spell_dmaul_item_wildshapers_hide: one roll per cast, then the tier's
                                   217093 on the wearer. Scaled (budget).
  217093  Wildshaper's Shape       10 sec: haste rating +100 (MOD_RATING, the stock haste mask; the secondary curve per
                                   tier) and 10% movement speed (every tier, G9 A). spell_dmaul_item_wildshapers_shape
                                   shows Alzzin's wolf (display 20180) unless the wearer is shapeshifted, transformed
                                   or mounted; a look only, not a form.
  217094  Felvine Scythe           Equip: a passive DUMMY proc aura. Landed melee and ranged hits, 15%, 10 sec internal
                                   cooldown; spell_dmaul_item_felvine_scythe: one roll per cast, an enemy in combat with
                                   no breakable crowd control, never player side, carrying no vine of the wearer's (any
                                   tier); then the tier's 217095. Scaled (budget).
  217095  Felvine                  Nature damage over time, attack power potency 20 a tick, every 2 sec for 8 sec;
                                   effect 2 DUMMY radius 8 yd = the jump's reach. spell_dmaul_item_felvine: when the
                                   target dies, on the wearer's next update the vine jumps with its remaining time to
                                   the nearest enemy in combat within 8 yd of the corpse (in its sight, no breakable
                                   crowd control, never player side, not vined by the wearer).
  217096  Link of the Binding      Use (2 min, off the GCD): 10 sec on the wearer, SCHOOL_ABSORB (every school, no
          Chain                    amount: spell_dmaul_item_link_of_the_binding_chain absorbs the share), effect 2
                                   DUMMY amount 30 = the share of each damaging hit (%), effect 3 DUMMY amount 6 = the
                                   spread's time (sec). Melee, ranged and spell hits; periodic ticks and the spread's
                                   own ticks excluded. One spell for every tier (30% on every tier, G14 A).
  217097  Binding Chain            the spread on the wearer: 6 sec, a PERIODIC_DUMMY every 1 sec. Each absorbed part is
                                   added on the wearer's next update and re-spreads the rest plus the part over a fresh
                                   6 sec; spell_dmaul_item_binding_chain deals each tick straight to health (no armor,
                                   no absorb), and it can kill. Not dispellable, not cancelable, kept through
                                   immunities.
  217098  Eye of Immol'thar        Equip: a passive DUMMY proc aura. Landed harmful magic and none class spells, 15%, 14
                                   sec internal cooldown; spell_dmaul_item_eye_of_immolthar: one roll per cast, an enemy
                                   in combat with no breakable crowd control, never player side, with no open eye of
                                   the wearer's (any tier); then the tier's 217099. Scaled (budget).
  217099  Gaze of Immol'thar       the eye on the target: 8 sec, a PERIODIC_DUMMY every 1 sec (a dummy: exactly 8 gazes,
                                   haste adds none). spell_dmaul_item_gaze_of_immolthar casts the tier's 217100 on
                                   each tick n with a growth of n.
  217100  Gaze of Immol'thar       the gaze: Shadow, spell power potency 5 (direct, T 1 sec), times effect 2's growth
                                   (spell_dmaul_item_gaze_of_immolthar_hit): tick n deals n times the first, 36 times
                                   the first over the 8 gazes.
  217101  Summoner's Severed Cuffs Equip: a passive DUMMY proc aura. The wearer's own helpful spells (hit phase);
                                   effect 1 DUMMY amount 10 = the reach from the first target (yd), effect 2 DUMMY
                                   amount 20 = the cooldown (sec). spell_dmaul_item_summoners_severed_cuffs: one roll
                                   per cast of a spell (not triggered, not an item's) that applies a periodic heal to a
                                   friendly target; the copy is that spell's periodic heal effects only (AddAura with
                                   their effect mask: never its direct part or another aura effect) on the most
                                   injured other group member (a player, below full health, in sight of the first
                                   target, not carrying that heal from the wearer). The cooldown starts only when a
                                   copy lands; a copy raises no proc, so it is never copied. One spell for every tier
                                   (G15 A).
  217102-217119  spare (HM-1)

DMG-HM2 (King Gordok, Da Court) takes 217120-217126 of its slice 217120-217139:

  217120  Cho'Rush's Gavel         Equip: a passive DUMMY aura, no proc. spell_dmaul_item_chorushs_gavel_interrupts (a
                                   module AllSpellScript, G11 A): a spell of the wearer's own with an interrupt effect
                                   that stopped an enemy's cast casts the tier's 217121 on the wearer. Scaled (budget).
  217121  Order in Da Court        8 sec: haste rating +100 (the secondary curve per tier); a later interrupt
                                   refreshes it, no internal cooldown.
  217122  Chain of Da Court        Equip: a passive DUMMY proc aura (amount 5 = the hits a strike takes). Landed melee
                                   and ranged hits, 100%; spell_dmaul_item_chain_of_da_court counts one per cast on one
                                   target (another target restarts the count there; misses raise nothing, G16 A); the
                                   fifth casts the tier's 217123. Scaled (budget).
  217123  Chain Lash               Physical, base potency 165 (HM2-Q2 B), armor applies, no dodge, parry or block.
  217124  Kingslayer's Pauldrons   Equip: a passive DUMMY proc aura (amount 30 = the health line, %). Damage taken;
                                   spell_dmaul_item_kingslayers_pauldrons: the hit that takes the wearer from 30% or
                                   more to below 30%, not while 217126 is on: 217125, then 217126. One spell for every
                                   tier (G17 A).
  217125  Kingslayer's Defiance    8 sec: 20% less damage taken (every tier, G9 A).
  217126  Defiance Spent           the visible 2 min lockout debuff (kept through death, as Closed Eye 217072).
  217127-217139  spare (HM-2)

**Sizing** (the Zul'Gurub hard mode method, its G-1 C constant): an effect is worth HARD_MODE_EFFECT_BUDGET (1.5) times
the stat budget the 0.7 effect discount took off its item: 0.3 x the 71 Epic item's full stat points (about 79.7 x the
slot multiplier: the Zul'Gurub 84 at 81 over the hard mode ladder's 1.0545) x 0.1% of output per point, of 2,700 DPS
(damage) or 4,000 HPS (healing), at 2,500 attack power and 1,160 spell power; a rating point is 0.1% of output. So about
97 DPS on the chest and the two-hander (slot 1.0), 54 DPS on the off-hand and 81 HPS on the trinket and the wrist
(0.5625). Rates: landed weapon hits 1.3 a sec, damaging spells 2/3 a sec (the Zul'Gurub ATTEMPTS). The table and its
per-tier values are in the STAGE-DMG-HM1 report; lib/test_dire_maul_hard_mode_items.py recomputes each from the data.
Link of the Binding Chain and the Cuffs grow nothing (a share and a cooldown), so they are not sized by budget.
HM-2: the Gavel's haste is sized on the one-hander (0.5625: about 54 DPS-equivalent) at one landed interrupt every 40
sec; the Chain's strike is 165 potency (user HM2-Q2 B, 2026-12-07: meets the neck's 54 DPS before armor; ruling
117's 100 was 0.61 of it); Kingslayer's Pauldrons grow nothing (a percent and a lockout).

Rules (HANDOFF section 4): damage reaches enemies already in combat only, never one under a crowd control damage
breaks, never a player side unit; a cast rolls once (the scripts' CastStamp guard); every payout carries
SUPPRESS_CASTER_PROCS and NO_REFLECTION where it hits an enemy, so none feeds a proc; the Uses keep 2 min, off the GCD;
item auras get no Proc Chance. Nothing is cast, removed or despawned inside an engine callback (the jump, the spread's
parts and the seed's replacement go through the wearer's next update). None of the looks were checked in game.
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.registry import pot_text, procs_on, scripted_by, spell

_TEXT_MASKS = {
    'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '',
    'Description_Lang_Mask': 16712190, 'AuraDescription_Lang_Mask': 16712190,
}

# Implicit targets (SharedDefines.h Targets)
_TARGET_UNIT_CASTER = 1
_TARGET_UNIT_TARGET_ENEMY = 6
_TARGET_UNIT_TARGET_ALLY = 21

_ATTR0_PASSIVE = 0x00000040
_ATTR0_AURA_IS_DEBUFF = 0x04000000
_ATTR0_NO_IMMUNITIES = 0x20000000
_ATTR0_NO_AURA_CANCEL = 0x80000000
_ATTR1_NO_REFLECTION = 0x00000080
_ATTR2_IGNORE_LINE_OF_SIGHT = 0x00000004
_ATTR3_SUPPRESS_CASTER_PROCS = 0x00010000
_ATTR3_ALLOW_AURA_WHILE_DEAD = 0x00100000

_DMG_CLASS_MAGIC = 1
_SCHOOL_MASK_ALL = 127
# CombatRating mask CR_HASTE_MELEE | CR_HASTE_RANGED | CR_HASTE_SPELL (the stock haste rating auras' value)
_HASTE_RATING_MASK = (1 << 17) | (1 << 18) | (1 << 19)

# spell_proc (SpellMgr.h)
_PROC_FLAG_DONE_MELEE_AUTO_ATTACK = 0x00000004
_PROC_FLAG_DONE_SPELL_MELEE_DMG_CLASS = 0x00000010
_PROC_FLAG_DONE_RANGED_AUTO_ATTACK = 0x00000040
_PROC_FLAG_DONE_SPELL_RANGED_DMG_CLASS = 0x00000100
_PROC_FLAG_DONE_SPELL_NONE_DMG_CLASS_POS = 0x00000400
_PROC_FLAG_DONE_SPELL_NONE_DMG_CLASS_NEG = 0x00001000
_PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_POS = 0x00004000
_PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG = 0x00010000
_PROC_SPELL_TYPE_DAMAGE = 0x1
_PROC_SPELL_TYPE_MASK_ALL = 0x7
_PROC_SPELL_PHASE_HIT = 0x2
_PROC_HIT_NORMAL_OR_CRITICAL = 0x1 | 0x2

# Landed melee and ranged swings and abilities (0x154).
_WEAPON_HITS = (_PROC_FLAG_DONE_MELEE_AUTO_ATTACK | _PROC_FLAG_DONE_SPELL_MELEE_DMG_CLASS
                | _PROC_FLAG_DONE_RANGED_AUTO_ATTACK | _PROC_FLAG_DONE_SPELL_RANGED_DMG_CLASS)
# Landed harmful magic and none class spells, no periodic tick (0x11000).
_HARMFUL_SPELLS = _PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG | _PROC_FLAG_DONE_SPELL_NONE_DMG_CLASS_NEG
# Landed helpful magic and none class spells, no periodic tick (0x4400).
_HELPFUL_SPELLS = _PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_POS | _PROC_FLAG_DONE_SPELL_NONE_DMG_CLASS_POS

# Stock looks and icons, read from Spell.dbc by spell (none checked in game yet).
_SV_LIFEBLOOM = 8145            # Lifebloom 33763
_ICON_LIFEBLOOM = 2101
_SV_REJUVENATION = 32           # Rejuvenation 774 (Alzzin's Wild Regeneration 7948 shares it)
_ICON_REJUVENATION = 64
_SV_DIRE_WOLF_FORM = 653        # Dire Wolf Form 22660, the aura Alzzin's wolf list 1149201 casts
_ICON_DIRE_WOLF_FORM = 67
_SV_WITHER = 139                # Wither 22662, Alzzin's Nature damage over time
_ICON_WITHER = 264
_SV_SHACKLE = 1507              # Shackle Undead 9484 (a chain)
_ICON_SHACKLE = 27
_SV_EYE_OF_IMMOLTHAR = 68       # Eye of Immol'thar 22909, the stock Eye's gaze
_ICON_EYE_OF_IMMOLTHAR = 99
_ICON_EYE_OF_KILROGG = 135      # Eye of Kilrogg 126
_ICON_RENEW = 321               # Renew 139

_USE_COOLDOWN_MS = 120000       # the doc's 2 min, off the GCD

# G-1 C (Zul'Gurub, user 2026-12-03): every hard mode effect is worth 1.5 times the stat budget its 0.7 discount
# removed. The Dire Maul hard mode items use the same constant (module docstring, Sizing).
HARD_MODE_EFFECT_BUDGET = 1.5

_SEED_GROW_S = 4                # the doc: "after 4 sec it blooms"
_SEED_BLOOM_S = 8               # "... and heals allies within 8 yd over 8 sec"
_SEED_TICK_MS = 1000
_SEED_RADIUS = 8.0
_SEED_TARGETS = 5               # G13 A: at most 5 per tick, most injured first
_BLOOM_POTENCY = 17.0
_HIDE_CHANCE, _HIDE_ICD_MS = 10.0, 20000
_SHAPE_MS = 10000
_SHAPE_HASTE_RATING = 100       # at level 60, 10 rating = 1% haste
_SHAPE_SPEED_PCT = 10
_SCYTHE_CHANCE, _SCYTHE_ICD_MS = 15.0, 10000
_VINE_MS, _VINE_TICK_MS = 8000, 2000
_VINE_POTENCY = 20.0
_VINE_JUMP_RADIUS = 8.0
_LINK_MS = 10000
_LINK_SHARE_PCT = 30            # G14 A: 30% on every tier
_SPREAD_S = 6
_SPREAD_TICK_MS = 1000
_EYE_CHANCE, _EYE_ICD_MS = 15.0, 14000
_GAZE_MS, _GAZE_TICK_MS = 8000, 1000
_GAZE_POTENCY = 5.0
_CUFFS_RADIUS = 10              # G15 A: within 10 yd of the first target
_CUFFS_COOLDOWN_S = 20


def _raw(desc: str = '', aura_desc: str = '', spell_level: int = 0, **more) -> dict:
    return {'SpellClassSet': 0, 'EquippedItemClass': -1, 'SpellLevel': spell_level, 'CastingTimeIndex': 1,
            'Description_Lang_enUS': desc, 'AuraDescription_Lang_enUS': aura_desc, **_TEXT_MASKS, **more}


def _dummy(amount: int, target: int = _TARGET_UNIT_CASTER, **more) -> Effect:
    """A DUMMY aura whose amount is `amount` (BasePoints + the 1 of the die)."""
    return Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=amount - 1,
                  implicit_target_a=target, **more)


def _equip_aura(spell_id: int, name: str, school: int, effects: list, desc: str, icon: int, notes: str, *,
                proc_type_mask: int, proc_chance: int) -> object:
    """A passive Equip aura on the wearer (an item's equip spell)."""
    return spell(
        id=spell_id, name=name, school=school, attributes=_ATTR0_PASSIVE, cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=-1,
        effects=effects, spell_icon_id=icon, notes=notes,
        raw_overrides=_raw(desc, ProcTypeMask=proc_type_mask, ProcChance=proc_chance),
    )


# =====================================================================================================================
# Hard mode: Alzzin the Wildshaper, The Nightmare Grove (DMG-HM1)

# --- Fel-ripe Seed (trinket, Use) ------------------------------------------------------------------------------------

fel_ripe_bloom_217091 = spell(
    id=217091, name='Fel-ripe Bloom', school=School.NATURE, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
    effects=[Effect(type=EffectType.HEAL, sp_potency=_BLOOM_POTENCY, potency_kind='heal', time_basis_ms=_SEED_TICK_MS,
                    implicit_target_a=_TARGET_UNIT_TARGET_ALLY)],
    spell_icon_id=_ICON_REJUVENATION,
    notes='Dire Maul hard mode, Fel-ripe Seed: one bloom heal, cast by the wearer (triggered) from '
          'spell_dmaul_item_fel_ripe_seed on each picked ally every second of the bloom. Spell power potency 17 '
          '(heal, T 1 s; about 410 at 1,160 spell power): 8 blooms on about 3 injured allies, about 9,800 a Use, '
          'about 82 HPS over the 2 min cooldown (1.5 x the removed budget on a trinket). DefenseType MAGIC (spell '
          'power, crit). IGNORE_LINE_OF_SIGHT: the script checks the sight from the seed, not the wearer. '
          'SUPPRESS_CASTER_PROCS: the bloom feeds no proc. Look: stock Rejuvenation SV 32.',
    raw_overrides=_raw('Heals the target for {pot1}.', spell_level=1, DefenseType=_DMG_CLASS_MAGIC,
                       SpellVisualID_1=_SV_REJUVENATION, AttributesEx2=_ATTR2_IGNORE_LINE_OF_SIGHT,
                       AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS),
)

fel_ripe_seed_217090 = spell(
    id=217090, name='Fel-ripe Seed', school=School.NATURE, cast_time_ms=0, cooldown_ms=_USE_COOLDOWN_MS,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=(_SEED_GROW_S + _SEED_BLOOM_S) * 1000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DUMMY, base_points=0, amplitude=_SEED_TICK_MS,
               implicit_target_a=_TARGET_UNIT_CASTER, radius_yards=_SEED_RADIUS),
        _dummy(_SEED_GROW_S),
        _dummy(_SEED_BLOOM_S),
    ],
    spell_icon_id=_ICON_LIFEBLOOM,
    notes='Dire Maul hard mode, Fel-ripe Seed (Alzzin, The Nightmare Grove, trinket), the Use: 2 min cooldown, off '
          'the GCD, a visible 12 s self aura. Effect 1 PERIODIC_DUMMY every 1 s, radius 8 yd (the bloom\'s reach, '
          'around the seed); effect 2 DUMMY amount 4 = the growing time in seconds, effect 3 DUMMY amount 8 = the '
          'bloom\'s time; MaxTargets 5. spell_dmaul_item_fel_ripe_seed plants the look-only Fel-ripe Seed (301356) at '
          'a collision-checked spot at the wearer\'s feet (G13 A); from tick 5 to tick 12 it casts the tier\'s 217091 '
          'on the most injured group members and their pets (players and pets, the wearer included, alive, below '
          'full health) within 8 yd of the seed and in its sight, at most 5 a tick. The wearer walking in or out '
          'changes nothing (the seed stays). One seed per wearer: a newer seed (another tier) sends the older away. '
          'The seed goes when the aura ends (its own timer catches a lost aura). A positive aura on the caster, so '
          'the bots\' "use trinket" action takes it. Look: stock Lifebloom SV 8145.',
    raw_overrides=_raw(
        'Plant a seed at your feet. After $s2 sec it blooms, healing up to $i injured allies within $a1 yd of it for '
        + pot_text(fel_ripe_bloom_217091) + ' every sec for $s3 sec.',
        'Your Fel-ripe Seed grows.',
        MaxTargets=_SEED_TARGETS, SpellVisualID_1=_SV_LIFEBLOOM, StartRecoveryCategory=0, StartRecoveryTime=0,
        AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS,
    ),
)
scripted_by(fel_ripe_seed_217090, 'spell_dmaul_item_fel_ripe_seed')

# --- Wildshaper's Hide (leather chest, Equip) ------------------------------------------------------------------------

wildshapers_shape_217093 = spell(
    id=217093, name="Wildshaper's Shape", school=School.NATURE, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=_SHAPE_MS,
    effects=[
        Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_RATING, base_points=_SHAPE_HASTE_RATING - 1,
               misc_value=_HASTE_RATING_MASK, implicit_target_a=_TARGET_UNIT_CASTER),
        Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_INCREASE_SPEED, base_points=_SHAPE_SPEED_PCT - 1,
               implicit_target_a=_TARGET_UNIT_CASTER),
    ],
    spell_icon_id=_ICON_DIRE_WOLF_FORM,
    notes='Dire Maul hard mode, Wildshaper\'s Hide: the Wildshaper\'s shape, cast by the wearer (triggered) from '
          'spell_dmaul_item_wildshapers_hide. 10 s: haste rating +100 (MOD_RATING, the stock melee + ranged + spell '
          'haste mask 917504; 10% haste at level 60 on the 71 tier) and 10% movement speed (MOD_INCREASE_SPEED, a '
          'percent: every tier, G9 A). MOD_RATING on haste is a secondary-curve rating, so each tier\'s copy scales '
          'by the secondary-curve ratio (1.3667 / 1.8444 / 2.5111): 100 / 137 / 184 / 251. At about 36% uptime (a '
          'proc every 27.7 s at 1.3 landed hits a second) about 36 rating on average, 1.5 x the removed budget on a '
          'chest. spell_dmaul_item_wildshapers_shape: the look, Alzzin\'s wolf (display 20180, the creature 4274 the '
          'stock Dire Wolf Form 22660 transforms him into), set by the script on apply unless the wearer is '
          'shapeshifted, transformed or mounted, and restored on removal while it still shows; a look only (hub '
          'ruling 117): no form, no ability changes, never over a real shapeshift. SUPPRESS_CASTER_PROCS. Look: stock '
          'Dire Wolf Form SV 653.',
    raw_overrides=_raw('Increases haste rating by $s1 and movement speed by $s2% for $d.',
                       'Haste rating increased by $s1. Movement speed increased by $s2%.', spell_level=1,
                       SpellVisualID_1=_SV_DIRE_WOLF_FORM, AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS),
)
scripted_by(wildshapers_shape_217093, 'spell_dmaul_item_wildshapers_shape')

wildshapers_hide_217092 = _equip_aura(
    217092, "Wildshaper's Hide", School.NATURE, [_dummy(1)],
    'Your melee and ranged attacks have a chance to give you the Wildshaper\'s shape for $217093d, increasing your '
    'haste rating by $217093s1 and your movement speed by $217093s2%. A look only: it is not a form and does not '
    'show over a shapeshift.',
    _ICON_DIRE_WOLF_FORM,
    'Dire Maul hard mode, Wildshaper\'s Hide (Alzzin, The Nightmare Grove, leather chest), the Equip: a passive aura '
    'with a proc. Effect 1 DUMMY, no number. spell_proc: landed melee and ranged swings and abilities (0x154), damage '
    'type, hit phase, normal or critical, 10%, 20 s internal cooldown (attempts grow with haste and targets, '
    'Systems.md section 5): about one shape every 27.7 s, about a third uptime (36%). '
    'spell_dmaul_item_wildshapers_hide: one roll per cast (an area ability rolls for its first target only), the '
    'wearer alive; then the tier\'s 217093 on the wearer. Item auras get no Proc Chance.',
    proc_type_mask=_WEAPON_HITS, proc_chance=int(_HIDE_CHANCE),
)
procs_on(wildshapers_hide_217092, proc_flags=_WEAPON_HITS, spell_type_mask=_PROC_SPELL_TYPE_DAMAGE,
         spell_phase_mask=_PROC_SPELL_PHASE_HIT, hit_mask=_PROC_HIT_NORMAL_OR_CRITICAL, chance=_HIDE_CHANCE,
         cooldown_ms=_HIDE_ICD_MS)
scripted_by(wildshapers_hide_217092, 'spell_dmaul_item_wildshapers_hide')

# --- Felvine Scythe (polearm, Equip) ---------------------------------------------------------------------------------

felvine_217095 = spell(
    id=217095, name='Felvine', school=School.NATURE, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=_VINE_MS,
    effects=[
        Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DAMAGE, ap_potency=_VINE_POTENCY,
               potency_kind='periodic', amplitude=_VINE_TICK_MS, implicit_target_a=_TARGET_UNIT_TARGET_ENEMY),
        _dummy(1, _TARGET_UNIT_TARGET_ENEMY, radius_yards=_VINE_JUMP_RADIUS),
    ],
    spell_icon_id=_ICON_WITHER,
    notes='Dire Maul hard mode, Felvine Scythe: the vine, cast by the wearer (triggered) from '
          'spell_dmaul_item_felvine_scythe on the enemy hit, or from a jump. Nature damage over time, attack power '
          'potency 20 a tick (periodic, T 2 s; about 380 at 2,500 attack power), a tick every 2 s for 8 s (4 ticks, '
          'about 1,530 a vine; haste adds ticks like any DoT); one vine every 15.1 s on one target, about 101 DPS, '
          '1.5 x the removed budget on a two-hander (the jumps are the pack bonus). Effect 2 DUMMY, radius 8 yd: the '
          'jump\'s reach. spell_dmaul_item_felvine: when the target dies (AURA_REMOVE_BY_DEATH) with 2 s or more '
          'left, the wearer (alive, same map) casts the same tier\'s 217095 on its next update on the nearest enemy '
          'within 8 yd of the corpse and in its sight that is alive, attackable, fighting the wearer or the group, '
          'not under a crowd control damage breaks, never a player or a unit a player controls and not carrying a '
          'vine of the wearer\'s; the new vine keeps the remaining time (so a chain of deaths cannot run it forever). '
          'DefenseType MAGIC (the Zul\'Gurub Venom\'s: attack power potency on a Nature DoT). IGNORE_LINE_OF_SIGHT '
          '(the jump is checked from the corpse). NO_REFLECTION, SUPPRESS_CASTER_PROCS. Look: Alzzin\'s Wither (SV '
          '139, icon 264).',
    raw_overrides=_raw('Deals {pot1} Nature damage every $t1 sec for $d.', 'Taking Nature damage every $t1 sec.',
                       spell_level=1, DefenseType=_DMG_CLASS_MAGIC, SpellVisualID_1=_SV_WITHER,
                       AttributesEx=_ATTR1_NO_REFLECTION, AttributesEx2=_ATTR2_IGNORE_LINE_OF_SIGHT,
                       AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS),
)
scripted_by(felvine_217095, 'spell_dmaul_item_felvine')

felvine_scythe_217094 = _equip_aura(
    217094, 'Felvine Scythe', School.NATURE, [_dummy(1)],
    'Your melee and ranged attacks have a chance to wrap the target in felvine, dealing ' + pot_text(felvine_217095)
    + ' Nature damage every $217095t1 sec for $217095d. If the target dies, the vine jumps with its remaining time to '
    'another enemy in combat within $217095a2 yd.',
    _ICON_WITHER,
    'Dire Maul hard mode, Felvine Scythe (Alzzin, The Nightmare Grove, polearm), the Equip: a passive aura with a '
    'proc. Effect 1 DUMMY, no number. spell_proc: landed melee and ranged swings and abilities (0x154), damage type, '
    'hit phase, normal or critical, 15%, 10 s internal cooldown (longer than the vine, so one target is free again '
    'when it ends). spell_dmaul_item_felvine_scythe: one roll per cast (a cleave vines one enemy), the target alive, '
    'attackable, in combat, not under a crowd control damage breaks, never a player side unit and carrying no vine of '
    'the wearer\'s (any tier: a proc on a vined target refreshes nothing and starts no cooldown); then the tier\'s '
    '217095 on it. Item auras get no Proc Chance.',
    proc_type_mask=_WEAPON_HITS, proc_chance=int(_SCYTHE_CHANCE),
)
procs_on(felvine_scythe_217094, proc_flags=_WEAPON_HITS, spell_type_mask=_PROC_SPELL_TYPE_DAMAGE,
         spell_phase_mask=_PROC_SPELL_PHASE_HIT, hit_mask=_PROC_HIT_NORMAL_OR_CRITICAL, chance=_SCYTHE_CHANCE,
         cooldown_ms=_SCYTHE_ICD_MS)
scripted_by(felvine_scythe_217094, 'spell_dmaul_item_felvine_scythe')

# =====================================================================================================================
# Hard mode: Immol'thar, Chain Him Yourselves (DMG-HM1)

# --- Link of the Binding Chain (trinket, Use) ------------------------------------------------------------------------

binding_chain_217097 = spell(
    id=217097, name='Binding Chain', school=School.NORMAL,
    attributes=_ATTR0_AURA_IS_DEBUFF | _ATTR0_NO_IMMUNITIES | _ATTR0_NO_AURA_CANCEL, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=_SPREAD_S * 1000,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DUMMY, base_points=0,
                    amplitude=_SPREAD_TICK_MS, implicit_target_a=_TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_SHACKLE,
    notes='Dire Maul hard mode, Link of the Binding Chain: the spread on the wearer, cast by the wearer (triggered) on '
          'its next update after a hit was absorbed by 217096, which then hands the part over. 6 s, a PERIODIC_DUMMY '
          'every 1 s (a dummy: no haste ticks). Each part re-spreads the remaining total plus the part over a fresh '
          '6 s (the recast resets the duration and the tick timer); spell_dmaul_item_binding_chain deals the total '
          'divided by the ticks left on each tick, the rest on the last, straight to health (Unit::DealDamage, '
          'SELF_DAMAGE: no armor, no absorb, no damage taken modifiers: the absorbed part already had them), and it '
          'can kill. Not dispellable (no dispel type), not cancelable (NO_AURA_CANCEL), kept through immunities '
          '(NO_IMMUNITIES, so a bubble does not wipe the stored damage); death ends it. A debuff (AURA_IS_DEBUFF). '
          'One spell for every tier. Look: stock Shackle Undead icon 27.',
    raw_overrides=_raw('Spread damage.', 'Taking the spread damage of your Link of the Binding Chain every sec.',
                       spell_level=1, AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS),
)
scripted_by(binding_chain_217097, 'spell_dmaul_item_binding_chain')

link_of_the_binding_chain_217096 = spell(
    id=217096, name='Link of the Binding Chain', school=School.NORMAL, cast_time_ms=0, cooldown_ms=_USE_COOLDOWN_MS,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=_LINK_MS,
    effects=[
        Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.SCHOOL_ABSORB, base_points=0,
               misc_value=_SCHOOL_MASK_ALL, implicit_target_a=_TARGET_UNIT_CASTER,
               potency_excluded='the spread: spell_dmaul_item_link_of_the_binding_chain absorbs a share of each hit '
                                '(an unlimited absorb, no amount)'),
        _dummy(_LINK_SHARE_PCT),
        _dummy(_SPREAD_S),
    ],
    spell_icon_id=_ICON_SHACKLE,
    notes='Dire Maul hard mode, Link of the Binding Chain (Immol\'thar, Chain Him Yourselves, trinket), the Use: 2 min '
          'cooldown, off the GCD, a visible 10 s self aura. Effect 1 SCHOOL_ABSORB, every school, unlimited (the '
          'script sets -1); effect 2 DUMMY amount 30 = the share of each damaging hit, in percent (30% on every tier, '
          'G14 A); effect 3 DUMMY amount 6 = the spread\'s time in seconds (217097\'s duration). '
          'spell_dmaul_item_link_of_the_binding_chain absorbs 30% of each melee, ranged or spell hit (DIRECT_DAMAGE or '
          'SPELL_DIRECT_DAMAGE: periodic ticks, the wearer\'s own damage and the spread\'s ticks excluded) and, on the '
          'wearer\'s next update (never inside the damage callback), casts 217097 on the wearer and adds the part to '
          'it. The total damage taken is unchanged; the Use turns spikes into a 6 s smear. One spell for every tier, '
          'so two tiers share one cooldown. A positive aura on the caster, so the bots\' "use trinket" action takes '
          'it. Look: stock Shackle Undead SV 1507.',
    raw_overrides=_raw(
        'For $d, $s2% of each damaging hit you take is held back and dealt to you over the next $s3 sec instead. '
        'Periodic damage is not held back. The held damage ignores armor and absorbs, cannot be removed and can kill '
        'you.',
        '$s2% of each damaging hit is held back and spread over $s3 sec.',
        SpellVisualID_1=_SV_SHACKLE, StartRecoveryCategory=0, StartRecoveryTime=0,
        AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS,
    ),
)
scripted_by(link_of_the_binding_chain_217096, 'spell_dmaul_item_link_of_the_binding_chain')

# --- Eye of Immol'thar (held in off-hand, Equip) ---------------------------------------------------------------------

gaze_of_immolthar_hit_217100 = spell(
    id=217100, name="Gaze of Immol'thar", school=School.SHADOW, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
    effects=[
        Effect(type=EffectType.SCHOOL_DAMAGE, sp_potency=_GAZE_POTENCY, potency_kind='direct',
               time_basis_ms=_GAZE_TICK_MS, implicit_target_a=_TARGET_UNIT_TARGET_ENEMY),
        Effect(type=EffectType.DUMMY, base_points=0, implicit_target_a=_TARGET_UNIT_TARGET_ENEMY),
    ],
    spell_icon_id=_ICON_EYE_OF_IMMOLTHAR,
    notes='Dire Maul hard mode, Eye of Immol\'thar: one gaze, cast by the wearer (triggered) from '
          'spell_dmaul_item_gaze_of_immolthar on each of the eye\'s 8 ticks. Shadow, spell power potency 5 (direct, '
          'T 1 s; about 36 at 1,160 spell power). Effect 2 DUMMY amount 1 = the growth, set per cast to the tick '
          'number (SPELLVALUE_BASE_POINT1); spell_dmaul_item_gaze_of_immolthar_hit multiplies the hit by it before '
          'crit and mitigation: tick n deals n times the first, 36 times over the 8 gazes (about 1,310 an eye; one '
          'eye every 24 s, about 54 DPS, 1.5 x the removed budget on an off-hand). '
          'DefenseType MAGIC. '
          'IGNORE_LINE_OF_SIGHT (the eye sits on the target and gazes from there, the wearer need not see it). '
          'NO_REFLECTION, SUPPRESS_CASTER_PROCS: the gazes feed no proc. '
          'No look of its own (the eye aura is the look).',
    raw_overrides=_raw('Deals {pot1} Shadow damage, more each second.', spell_level=1, DefenseType=_DMG_CLASS_MAGIC,
                       AttributesEx=_ATTR1_NO_REFLECTION, AttributesEx2=_ATTR2_IGNORE_LINE_OF_SIGHT,
                       AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS),
)
scripted_by(gaze_of_immolthar_hit_217100, 'spell_dmaul_item_gaze_of_immolthar_hit')

gaze_of_immolthar_217099 = spell(
    id=217099, name="Gaze of Immol'thar", school=School.SHADOW, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=_GAZE_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DUMMY, base_points=0,
                    amplitude=_GAZE_TICK_MS, implicit_target_a=_TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=_ICON_EYE_OF_IMMOLTHAR,
    notes='Dire Maul hard mode, Eye of Immol\'thar: the eye on the target, cast by the wearer (triggered) from '
          'spell_dmaul_item_eye_of_immolthar on the enemy the damaging spell hit. 8 s, a PERIODIC_DUMMY every 1 s '
          '(a dummy, so haste adds no gaze: exactly 8). spell_dmaul_item_gaze_of_immolthar: on tick n, while the '
          'wearer is alive on the target\'s map and the target alive and attackable, the wearer casts the tier\'s '
          '217100 at it with a growth of n. Look (HANDOFF 4.3: a stock visual on the target, no creature): the stock '
          'Eye of Immol\'thar 22909\'s visual SV 68 and icon 99 (unverified in game; creature 301357 stays spare). '
          'NO_REFLECTION. Its copies carry no number of their own; they only lead each tier to its own gaze.',
    raw_overrides=_raw('An eye gazes at the target for $d.', 'An eye of Immol\'thar gazes at you.', spell_level=1,
                       DefenseType=_DMG_CLASS_MAGIC, SpellVisualID_1=_SV_EYE_OF_IMMOLTHAR,
                       AttributesEx=_ATTR1_NO_REFLECTION, AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS),
)
scripted_by(gaze_of_immolthar_217099, 'spell_dmaul_item_gaze_of_immolthar')

eye_of_immolthar_217098 = _equip_aura(
    217098, "Eye of Immol'thar", School.SHADOW, [_dummy(1)],
    'Your damaging spells have a chance to open an eye above the target that gazes at it for $217099d, dealing '
    + pot_text(gaze_of_immolthar_hit_217100) + ' Shadow damage after 1 sec, and that much more each sec after.',
    _ICON_EYE_OF_KILROGG,
    'Dire Maul hard mode, Eye of Immol\'thar (Immol\'thar, Chain Him Yourselves, held in off-hand), the Equip: a '
    'passive aura with a proc (hub ruling 117: a proc, not a Use). Effect 1 DUMMY, no number. spell_proc: landed '
    'harmful magic and none class spells (0x11000, no periodic tick), damage type, hit phase, normal or critical, '
    '15%, 14 s internal cooldown: at 2/3 damaging casts a second, one eye every 24 s, a third uptime. '
    'spell_dmaul_item_eye_of_immolthar: one roll per cast, the target alive, attackable, in combat, not under a crowd '
    'control damage breaks, never a player side unit and with no open eye of the wearer\'s (any tier: no refresh); '
    'then the tier\'s 217099 on it. Item auras get no Proc Chance.',
    proc_type_mask=_HARMFUL_SPELLS, proc_chance=int(_EYE_CHANCE),
)
procs_on(eye_of_immolthar_217098, proc_flags=_HARMFUL_SPELLS, spell_type_mask=_PROC_SPELL_TYPE_DAMAGE,
         spell_phase_mask=_PROC_SPELL_PHASE_HIT, hit_mask=_PROC_HIT_NORMAL_OR_CRITICAL, chance=_EYE_CHANCE,
         cooldown_ms=_EYE_ICD_MS)
scripted_by(eye_of_immolthar_217098, 'spell_dmaul_item_eye_of_immolthar')

# --- Summoner's Severed Cuffs (cloth wrist, Equip) -------------------------------------------------------------------

summoners_severed_cuffs_217101 = _equip_aura(
    217101, "Summoner's Severed Cuffs", School.HOLY, [_dummy(_CUFFS_RADIUS), _dummy(_CUFFS_COOLDOWN_S)],
    'When you cast a heal over time effect, a copy of it also lands on the most injured other party member within $s1 '
    'yd of your target. Cannot occur more than once every $s2 sec. A copy is never copied.',
    _ICON_RENEW,
    'Dire Maul hard mode, Summoner\'s Severed Cuffs (Immol\'thar, Chain Him Yourselves, cloth wrist), the Equip: a '
    'passive aura with a proc (hub ruling 117: curbed). Effect 1 DUMMY amount 10 = the reach from the first target '
    '(yd), effect 2 DUMMY amount 20 = the cooldown (sec); neither grows (one spell for every tier, G15 A). '
    'spell_proc: landed helpful magic and none class spells (0x4400, no periodic tick), every spell type, hit phase, '
    'normal or critical, 100%, no engine cooldown. spell_dmaul_item_summoners_severed_cuffs: one roll per cast (the '
    'first target of a group heal) of a spell the wearer cast, not triggered, not an item\'s, that applies a '
    'periodic heal aura to a friendly unit; outside the cooldown it applies that spell\'s periodic heal effects only '
    '(AddAura with their effect mask: the heal over time, never the spell\'s direct heal or another aura effect it '
    'carries; Regrowth copies its HoT) by the wearer to the most injured other '
    'group member (a player, never a pet; the wearer counts) alive, below full health, within 10 yd of the first '
    'target and in its sight, not carrying that heal from the wearer already. The 20 s cooldown starts only when a '
    'copy lands. An aura applied by AddAura is no cast and raises no proc, so a copy is never copied. Item auras '
    'get no Proc Chance.',
    proc_type_mask=_HELPFUL_SPELLS, proc_chance=100,
)
procs_on(summoners_severed_cuffs_217101, proc_flags=_HELPFUL_SPELLS, spell_type_mask=_PROC_SPELL_TYPE_MASK_ALL,
         spell_phase_mask=_PROC_SPELL_PHASE_HIT, hit_mask=_PROC_HIT_NORMAL_OR_CRITICAL, chance=100.0)
scripted_by(summoners_severed_cuffs_217101, 'spell_dmaul_item_summoners_severed_cuffs')

# =====================================================================================================================
# Hard mode: King Gordok, Da Court (DMG-HM2: 217120-217126 of its slice 217120-217139, the same helpers and layout)

_PROC_FLAG_TAKEN_DAMAGE = 0x00100000    # any damage taken (the Eye of the Demon set bonus's row)
_ATTR0_NO_ACTIVE_DEFENSE = 0x00200000   # no dodge, parry or block on a physical payout
_DMG_CLASS_MELEE = 2
_PROC_PAYOUT_MS = 1500                  # an off-GCD proc payout's time basis (the Counterattack Lodestone's)

_ICON_PUMMEL = 756              # Pummel 6552
_ICON_HAMMER_OF_JUSTICE = 302   # Hammer of Justice 853
_SV_BATTLE_SHOUT = 246          # Battle Shout 6673
_ICON_CONCUSSION_BLOW = 25      # Concussion Blow 12809
_SV_CONCUSSION_BLOW = 2719
_ICON_LAST_STAND = 177          # Last Stand 12975
_ICON_SHIELD_WALL = 281         # Shield Wall 871
_SV_SHIELD_WALL = 345

_GAVEL_MS = 8000                # the doc: Haste for 8 sec
_GAVEL_HASTE_RATING = 100       # 10% haste at level 60 on the 71 tier (the Wildshaper's Shape's rating)
_CHAIN_EVERY = 5                # the doc: every fifth hit in a row on one target
_CHAIN_BASE_POTENCY = 165.0     # HM2-Q2 B (user 2026-12-07): ruling 117's flat strike, sized to the budget
_PAULDRONS_LINE_PCT = 30        # G17 A: the crossing below 30% health
_PAULDRONS_PCT = 20             # G17 A: 20% less damage taken, on every tier (G9 A)
_PAULDRONS_MS = 8000
_PAULDRONS_LOCKOUT_MS = 120000  # the doc: 2 min lockout

# --- Cho'Rush's Gavel (one-hand mace, Equip) -------------------------------------------------------------------------

order_in_da_court_217121 = spell(
    id=217121, name='Order in Da Court', school=School.NORMAL, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=_GAVEL_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_RATING, base_points=_GAVEL_HASTE_RATING - 1,
                    misc_value=_HASTE_RATING_MASK, implicit_target_a=_TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_HAMMER_OF_JUSTICE,
    notes='Dire Maul hard mode, Cho\'Rush\'s Gavel: the haste, cast by the wearer (triggered) on itself from '
          'spell_dmaul_item_chorushs_gavel_interrupts when a spell of the wearer\'s own stopped an enemy\'s cast. '
          '8 s: haste rating +100 (MOD_RATING, the stock melee + ranged + spell haste mask 917504; 10% haste at '
          'level 60 on the 71 tier). A later interrupt refreshes it to 8 s (the same spell from the same caster); no '
          'internal cooldown (the interrupt spells\' own cooldowns are the limit, G11 A). MOD_RATING on haste is a '
          'secondary-curve rating, so each tier\'s copy scales by the secondary-curve ratio (1.3667 / 1.8444 / '
          '2.5111): 100 / 137 / 184 / 251. At about 20% uptime (one landed interrupt every 40 s over a dungeon, '
          'pulls with no cast to stop included) about 20 rating on average, 1.5 x the removed budget on a '
          'one-hander. SUPPRESS_CASTER_PROCS. Look: stock Battle Shout SV 246, Hammer of Justice icon 302.',
    raw_overrides=_raw('Increases haste rating by $s1 for $d.', 'Haste rating increased by $s1.', spell_level=1,
                       SpellVisualID_1=_SV_BATTLE_SHOUT, AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS),
)

chorushs_gavel_217120 = _equip_aura(
    217120, "Cho'Rush's Gavel", School.NORMAL, [_dummy(1)],
    'When one of your spells interrupts an enemy\'s spellcasting, your haste rating is increased by $217121s1 for '
    '$217121d.',
    _ICON_PUMMEL,
    'Dire Maul hard mode, Cho\'Rush\'s Gavel (King Gordok, Da Court, one-hand mace), the Equip: a passive aura with no '
    'proc (ProcTypeMask 0, no spell_proc row): no proc flag reports an interrupt (PROC_HIT_INTERRUPT is unused), so '
    'spell_dmaul_item_chorushs_gavel_interrupts, a module AllSpellScript (no core edit, no spell_script_names row), '
    'does it: its OnSpellCastCancel stamps a creature whose cast was stopped not by itself and could be stopped by an '
    'interrupt effect (PreventionType SILENCE with the interrupt flag, the conditions of Spell::EffectInterruptCast); '
    'its OnSpellCast, which the engine runs after the cast\'s launch phase (where the interrupt effect acts), gives '
    'the tier\'s 217121 when a spell with an interrupt effect that the wearer cast (not a pet\'s, G11 A; Systems.md '
    'section 5) hit a unit stamped in the same game tick. Effect 1 DUMMY, no number. Item auras get no Proc Chance. '
    'Scaled (budget): the copies carry their own haste.',
    proc_type_mask=0, proc_chance=0,
)

# --- Chain of Da Court (neck, Equip) ---------------------------------------------------------------------------------

chain_lash_217123 = spell(
    id=217123, name='Chain Lash', school=School.NORMAL, attributes=_ATTR0_NO_ACTIVE_DEFENSE, cast_time_ms=0,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_potency=_CHAIN_BASE_POTENCY, potency_kind='direct',
                    time_basis_ms=_PROC_PAYOUT_MS, implicit_target_a=_TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=_ICON_CONCUSSION_BLOW,
    notes='Dire Maul hard mode, Chain of Da Court: the strike, cast by the wearer (triggered) from '
          'spell_dmaul_item_chain_of_da_court on the enemy the fifth hit landed on. Physical, base potency 165 (hub '
          'ruling 117: a flat amount on the level curve, no attack power; HM2-Q2 B sized it to the budget, about '
          '212 at level 60 before armor), T 1.5 s; the tier copies scale it by item level (primary ratio 1.0545 / '
          '1.1091 / 1.2545). DefenseType MELEE '
          '(armor applies, melee crit) with NO_ACTIVE_DEFENSE (it follows a landed hit: no dodge, parry or block). '
          'NO_REFLECTION; SUPPRESS_CASTER_PROCS: it rolls no procs and, being triggered, never counts toward the '
          'chain. Look: stock Concussion Blow SV 2719, icon 25.',
    raw_overrides=_raw('Strikes the enemy for {pot1} Physical damage.', spell_level=1, DefenseType=_DMG_CLASS_MELEE,
                       SpellVisualID_1=_SV_CONCUSSION_BLOW, AttributesEx=_ATTR1_NO_REFLECTION,
                       AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS),
)

chain_of_da_court_217122 = _equip_aura(
    217122, 'Chain of Da Court', School.NORMAL, [_dummy(_CHAIN_EVERY)],
    'Every $s1th melee or ranged hit in a row on one target strikes it again for ' + pot_text(chain_lash_217123)
    + ' Physical damage. A hit on another target starts the count there; a miss neither counts nor breaks the chain.',
    _ICON_SHACKLE,
    'Dire Maul hard mode, Chain of Da Court (King Gordok, Da Court, neck), the Equip: a passive aura with a proc (hub '
    'ruling 117: a flat strike, not a share of the hit). Effect 1 DUMMY amount 5 = the hits a strike takes. '
    'spell_proc: landed melee and ranged swings and abilities (0x154), damage type, hit phase, normal or critical '
    '(a miss, dodge or parry raises no event: it neither counts nor resets, G16 A), 100%, no internal cooldown. '
    'spell_dmaul_item_chain_of_da_court: one count per cast (a cleave counts its first target), one counter per '
    'wearer; a landed hit on the counted target adds one, one on another target restarts the count there at one; '
    'the fifth casts the tier\'s 217123 on that target and starts again at zero. A hit on a player or a unit a '
    'player controls counts nothing (PvE only). Triggered hits raise no event (no TRIGGERED_CAN_PROC), so the strike '
    'never counts. About one strike every 3.8 s at 1.3 landed hits a second. Item auras get no Proc Chance.',
    proc_type_mask=_WEAPON_HITS, proc_chance=100,
)
procs_on(chain_of_da_court_217122, proc_flags=_WEAPON_HITS, spell_type_mask=_PROC_SPELL_TYPE_DAMAGE,
         spell_phase_mask=_PROC_SPELL_PHASE_HIT, hit_mask=_PROC_HIT_NORMAL_OR_CRITICAL, chance=100.0)
scripted_by(chain_of_da_court_217122, 'spell_dmaul_item_chain_of_da_court')

# --- Kingslayer's Pauldrons (plate shoulder, Equip) ------------------------------------------------------------------

kingslayers_defiance_217125 = spell(
    id=217125, name="Kingslayer's Defiance", school=School.NORMAL, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=_PAULDRONS_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_TAKEN,
                    base_points=-_PAULDRONS_PCT - 1, misc_value=_SCHOOL_MASK_ALL,
                    implicit_target_a=_TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_SHIELD_WALL,
    notes='Dire Maul hard mode, Kingslayer\'s Pauldrons: the guard, cast by the wearer (triggered) on itself from '
          'spell_dmaul_item_kingslayers_pauldrons. 8 s: 20% less damage taken in every school '
          '(MOD_DAMAGE_PERCENT_TAKEN, BasePoints -21 + DieSides 1), 20% on every tier (G9 A, G17 A). A positive '
          'aura (cancelable). SUPPRESS_CASTER_PROCS. One spell for every tier. Look: stock Shield Wall SV 345, '
          'icon 281.',
    raw_overrides=_raw('Reduces all damage taken by $s1% for $d.', 'All damage taken reduced by $s1%.', spell_level=1,
                       SpellVisualID_1=_SV_SHIELD_WALL, AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS),
)

defiance_spent_217126 = spell(
    id=217126, name='Defiance Spent', school=School.NORMAL, attributes=_ATTR0_AURA_IS_DEBUFF | _ATTR0_NO_IMMUNITIES,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=_PAULDRONS_LOCKOUT_MS,
    effects=[_dummy(1)],
    spell_icon_id=_ICON_LAST_STAND,
    notes='Dire Maul hard mode, Kingslayer\'s Pauldrons: the visible 2 min lockout (G17 A), a DUMMY debuff on the '
          'wearer, cast by spell_dmaul_item_kingslayers_pauldrons only once 217125 landed (a remembered state only '
          'after the aura landed). While it is on, the crossing does nothing. Kept through immunities '
          '(NO_IMMUNITIES: a bubble does not end the lockout) and through death (ALLOW_AURA_WHILE_DEAD, the Eye of the '
          'Demon\'s Closed Eye 217072 and the ZG / Stockade lockouts: a wipe does not reset it). One spell for every '
          'tier.',
    raw_overrides=_raw('Your Kingslayer\'s Pauldrons cannot protect you again yet.',
                       'Your Kingslayer\'s Pauldrons cannot protect you again yet.', spell_level=1,
                       AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS | _ATTR3_ALLOW_AURA_WHILE_DEAD),
)

kingslayers_pauldrons_217124 = _equip_aura(
    217124, "Kingslayer's Pauldrons", School.NORMAL, [_dummy(_PAULDRONS_LINE_PCT)],
    'When a hit takes you below $s1% health, all damage you take is reduced by $217125s1% for $217125d. This effect '
    'cannot occur again for $217126d.',
    _ICON_LAST_STAND,
    'Dire Maul hard mode, Kingslayer\'s Pauldrons (King Gordok, Da Court, plate shoulder), the Equip: a passive aura '
    'with a proc. Effect 1 DUMMY amount 30 = the health line (%). spell_proc: any damage taken (0x00100000, the Eye of '
    'the Demon set bonus\'s row), 100% (a health line, not a chance), no engine cooldown. '
    'spell_dmaul_item_kingslayers_pauldrons: the damage that left the wearer alive below 30% from 30% or more (health '
    'now plus the damage, the Eye of the Demon\'s crossing), not while 217126 is on; then 217125 on the wearer and, '
    'once it landed, the lockout 217126 (G17 A). One spell for every tier (a percent and a lockout: nothing grows). '
    'Item auras get no Proc Chance.',
    proc_type_mask=_PROC_FLAG_TAKEN_DAMAGE, proc_chance=100,
)
procs_on(kingslayers_pauldrons_217124, proc_flags=_PROC_FLAG_TAKEN_DAMAGE, chance=100.0)
scripted_by(kingslayers_pauldrons_217124, 'spell_dmaul_item_kingslayers_pauldrons')
