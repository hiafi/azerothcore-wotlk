"""
The Zul'Farrak list item effects that are not stock spells: Call of Sul'thraze, the Use on every tier of Jang'thraze
the Protector (zul_farrak.py), and Martyr's Reliquary's Use (healer trinket effects, 2026-12-09,
.agents/plans/healer-trinket-effects/, user pick A). User ruling 2026-11-25, option A: the join is tier matched. A
Jang'thraze and a Sang'thraze of the same tier make the Sul'thraze of that tier, Normal to the last empowered tier;
mixed tiers are refused and nothing is used up.

  213808  Call of Sul'thraze      the stock 11654 (look, icon, 10 sec cast, self, interrupt flags) without its Create
                                  Item effect and its reagent: one DUMMY effect on the caster. The client refuses a
                                  cast over a missing reagent entry by itself, so a reagent can only ever name one tier.
                                  spell_zf_call_of_sulthraze (modules/mod-dungeon-bosses src/ZulFarrak/
                                  sulthraze_join.cpp) finds the tier of the Jang'thraze that is used and of the
                                  Sang'thraze in item_budget_variant, uses up the Sang'thraze and makes the sword; the
                                  engine uses up Jang'thraze (the Use slot's charges -1, as stock). One spell for every
                                  tier: it carries no number.
  213809  Martyr's Reliquary      Use (2 min, off the GCD): the wearer gives up 10% of its maximum health (never
                                  below 1 health: the cost cannot kill); 15 sec on the wearer, healing done +30%
                                  (MOD_HEALING_DONE_PERCENT), 3 charges. spell_proc: landed helpful spells (magic and
                                  none class, positive; periodic ticks and triggered spells never count), 100%, a
                                  charge each. spell_zf_item_martyrs_reliquary: the health cost (effect 2's amount);
                                  a charge only for the wearer's own spell (not an item's) on a living friendly unit,
                                  the wearer included, one per cast. One spell for every tier (percents only).
  213810  Vessel of Lost Souls    Equip (not tier scaled), the caster and melee trinkets (dps trinket effects stage
                                  1, 2026-12-10, .agents/plans/dps-trinket-effects/, user pick A; dps_trinket_kit.py
                                  has the shared rules; scripts in src/DpsTrinkets/dps_trinkets.cpp): any landed damage
                                  (0x51154), 100%, marks the enemy hit with 213811; a kill (0x2) takes the soul of
                                  an unmarked enemy at once (spell_zf_item_vessel_of_lost_souls_equip: a killing hit
                                  cannot mark).
  213811  Soulmark                5 sec debuff, no effect. spell_zf_item_vessel_soulmark: an enemy that dies marked
                                  gives the wearer (still wearing the vessel) a Lost Soul.
  213812  Lost Soul               the souls: a visible stacking buff, up to 5, 2 min, refreshed by each soul.
  213813  Release Souls           Use (1 min, off the GCD, 40 yd, needs a soul): spell_zf_item_vessel_of_lost_souls
                                  spends every soul and casts the tier's 213814 at the enemy once per soul.
  213814  Soul Bolt               Shadow, base potency 100 only (rebase exempt: about 268 at level 60 on the Heroic
                                  tier, a soul).
  213815  Heads                   Ill-gotten Coin's Use (2 min, off the GCD): critical strike rating +100 for 15 sec;
                                  spell_zf_item_ill_gotten_coin makes it tails half the time.
  213816  Tails                   haste rating +100 for 15 sec.
  213817-213839  spare (the reservation `zul_farrak_items`, 213800-213839; 213800-213807 are
                 zul_farrak_hard_mode_effects.py)

**Martyr's Reliquary sizing** (the wailing_caverns_effects.py "Sizing" method at the Heroic tier): the effect is worth
about the stat budget the 0.7 discount took off the trinket, 0.3 x 66 x 0.5625 = about 11 stat points, about 1.1% of
output. Three helpful casts at +30% add 0.9 of an average cast every 2 min; at about 0.65 helpful casts a second that
is 0.9 / (120 x 0.65) = about 1.15% of the wearer's healing, less the charges a buff or a shield spends and the health
cost. The values are the plan's (30%, 3 spells, 15 sec, 10% health, 2 min); no tier copies (nothing in it grows with
the item level: the bonus is a share of the wearer's own healing). A heal over time cast in the window keeps the
bonus for its whole duration, past the 15 sec, so the real share is a little higher.

**How the bonus lands** (review finding 2): MOD_HEALING_DONE_PERCENT is read when a heal is computed. A direct heal
computes every target at launch (Spell::EffectHeal, LAUNCH_TARGET), before any target's hit spends a charge, so an
area direct heal gains on every target, the last charge included. A heal over time snapshots its tick at application
(AuraEffect::CalculateAmount; ticks recompute only for dynamic objects), so one cast in the window keeps +30% on every
tick even after the aura ends, and one cast before the window gains nothing. An area heal over time (Wild Growth)
computes each target at its own hit, after the first target's hit spends a charge: on the third charge the aura ends
there, and only that first target gains. Accepted as is (the last charge of three, on one spell shape); deferring the
removal by an update would fix it if it matters.

The stock spell 11654 and the items it names stay as they are. Only 9380, a second stock Jang'thraze entry that nothing
hands out, still casts it.
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.registry import pot_text, procs_on, scripted_by, spell

from source.items import dps_trinket_kit as kit

_TARGET_UNIT_CASTER = 1
_ATTR0_DO_NOT_LOG = 0x00000100
_ATTR3_SUPPRESS_CASTER_PROCS = 0x00010000
_INTERRUPT_FLAGS = 15               # movement, pushback, interrupt, auto attack (11654)
_CAST_MS = 10000                    # cast time index 7 (11654)
_SV_CALL_OF_SULTHRAZE = 76          # 11654
_ICON_CALL_OF_SULTHRAZE = 2667      # 11654

call_of_sulthraze_213808 = spell(
    id=213808, name="Call of Sul'thraze", school=School.NORMAL, attributes=_ATTR0_DO_NOT_LOG, cast_time_ms=_CAST_MS,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=0,
    effects=[Effect(type=EffectType.DUMMY, implicit_target_a=_TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_CALL_OF_SULTHRAZE,
    notes='Zul\'Farrak, Jang\'thraze the Protector (every tier), the Use: the tier-matched join (user 2026-11-25, '
          'option A). The stock 11654 with a DUMMY instead of its Create Item and without its reagent (a reagent names '
          'one tier and the client enforces it). spell_zf_call_of_sulthraze joins it with a Sang\'thraze of the same '
          'tier into that tier\'s Sul\'thraze and refuses mixed tiers, a full bag, a second unique Sul\'thraze and a '
          'cast without the sword. The engine uses up Jang\'thraze (charges -1). Look: stock 11654 (SV 76).',
    raw_overrides={
        'SpellClassSet': 0, 'EquippedItemClass': -1, 'InterruptFlags': _INTERRUPT_FLAGS, 'ProcChance': 101,
        'SpellVisualID_1': _SV_CALL_OF_SULTHRAZE, 'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190,
        'NameSubtext_Lang_enUS': '', 'Description_Lang_Mask': 16712190, 'AuraDescription_Lang_Mask': 16712190,
        'Description_Lang_enUS': "Combines Jang'thraze with a Sang'thraze of the same tier to form the mighty sword, "
                                 "Sul'thraze. Both halves are used up.",
        'AuraDescription_Lang_enUS': '',
    },
)
scripted_by(call_of_sulthraze_213808, 'spell_zf_call_of_sulthraze')

# --- Martyr's Reliquary (trinket, Use) ------------------------------------------------------------------------------

# spell_proc (SpellMgr.h): "your helpful spells", landed positive magic and none class spells (0x4400; periodic ticks
# are not in the flags), a heal or a spell that neither heals nor damages (a buff, a shield, a heal over time's
# application). User ruling 2026-12-09 (docs/Systems.md section 5); the script leaves out self-only spells (seals,
# forms, mounts: every effect on the caster only; user decision 2026-12-09, option B), so they spend no charge.
_PROC_FLAG_DONE_SPELL_NONE_DMG_CLASS_POS = 0x00000400
_PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_POS = 0x00004000
_HELPFUL_SPELLS = _PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_POS | _PROC_FLAG_DONE_SPELL_NONE_DMG_CLASS_POS
_HELPFUL_TYPES = 0x2 | 0x4                  # PROC_SPELL_TYPE_HEAL | PROC_SPELL_TYPE_NO_DMG_HEAL
_PROC_SPELL_PHASE_HIT = 0x2
_PROC_HIT_NORMAL_OR_CRITICAL = 0x1 | 0x2

_SV_DIVINE_FAVOR = 7424             # Divine Favor 20216
_ICON_BLOOD_LINK = 3224             # Blood Link 72202 (a life given)

_RELIQUARY_MS = 15000
_RELIQUARY_COOLDOWN_MS = 120000
_RELIQUARY_HEALING_PCT = 30
_RELIQUARY_HEALTH_PCT = 10
_RELIQUARY_CHARGES = 3

martyrs_reliquary_213809 = spell(
    id=213809, name="Martyr's Reliquary", school=School.HOLY, cast_time_ms=0, cooldown_ms=_RELIQUARY_COOLDOWN_MS,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=_RELIQUARY_MS,
    effects=[
        Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_HEALING_DONE_PERCENT,
               base_points=_RELIQUARY_HEALING_PCT - 1, implicit_target_a=_TARGET_UNIT_CASTER),
        Effect(type=EffectType.DUMMY, base_points=_RELIQUARY_HEALTH_PCT - 1, implicit_target_a=_TARGET_UNIT_CASTER),
    ],
    spell_icon_id=_ICON_BLOOD_LINK,
    notes='Zul\'Farrak list, Martyr\'s Reliquary (Theka the Martyr, trinket, Intellect), the Use (healer trinket '
          'effects, user pick A): 2 min cooldown, off the GCD (StartRecoveryCategory 0). Effect 1 a visible 15 s aura '
          'on the wearer, healing done +30% (MOD_HEALING_DONE_PERCENT; BasePoints 29 + DieSides 1), 3 charges; effect '
          '2 DUMMY amount 10 = the health cost in percent of maximum health. spell_zf_item_martyrs_reliquary: on the '
          'cast the wearer loses 10% of its maximum health, never more than leaves it at 1 (the cost cannot kill; no '
          'combat log line, the Life Tap way); spell_proc: landed helpful magic and none class spells (0x4400), heal '
          'or no-heal type, hit phase, normal or critical, 100%, a charge each, and the aura script passes only the '
          'wearer\'s own spell (not an item\'s, so not the Use itself) on a living friendly unit, once per cast (an '
          'area heal spends one charge). The third charge ends the aura. A direct heal gains on every target; a heal '
          'over time keeps the bonus it was applied with; on the last charge an area heal over time gains on its '
          'first target only (module docstring, "How the bonus lands"). One spell for every tier: nothing in it '
          'grows with the item level. A positive aura on the caster, so the bots\' "use trinket" action presses it. '
          'SUPPRESS_CASTER_PROCS. Look: stock Divine Favor SV 7424, Blood Link icon 3224.',
    raw_overrides={
        'SpellClassSet': 0, 'EquippedItemClass': -1, 'CastingTimeIndex': 1, 'ProcTypeMask': _HELPFUL_SPELLS,
        'ProcChance': 100, 'ProcCharges': _RELIQUARY_CHARGES, 'SpellVisualID_1': _SV_DIVINE_FAVOR,
        'StartRecoveryCategory': 0, 'StartRecoveryTime': 0, 'AttributesEx3': _ATTR3_SUPPRESS_CASTER_PROCS,
        'Name_Lang_Mask': 16712190, 'NameSubtext_Lang_Mask': 16712190, 'NameSubtext_Lang_enUS': '',
        'Description_Lang_Mask': 16712190, 'AuraDescription_Lang_Mask': 16712190,
        'Description_Lang_enUS': f'Give up $s2% of your maximum health to increase your healing by $s1% for your next '
                                 f'{_RELIQUARY_CHARGES} helpful spells within $d. The health cost cannot kill you.',
        'AuraDescription_Lang_enUS': 'Healing increased by $s1%.',
    },
)
procs_on(martyrs_reliquary_213809, proc_flags=_HELPFUL_SPELLS, spell_type_mask=_HELPFUL_TYPES,
         spell_phase_mask=_PROC_SPELL_PHASE_HIT, hit_mask=_PROC_HIT_NORMAL_OR_CRITICAL, chance=100.0,
         charges=_RELIQUARY_CHARGES)
scripted_by(martyrs_reliquary_213809, 'spell_zf_item_martyrs_reliquary')

# =====================================================================================================================
# The caster and melee trinkets (dps trinket effects stage 1, 2026-12-10; dps_trinket_kit.py has the shared rules)

# Stock looks and icons, read from Spell.dbc by spell (none checked in game yet).
_ICON_DRAIN_SOUL = 113          # Drain Soul 1120
_ICON_SOULSTONE = 92            # Soulstone Resurrection 20707
_SV_RIBBON_OF_SOULS = 4341      # Ribbon of Souls 22821
_SV_COIN = 254                  # the plan's pick
_ICON_COIN = 83

# Vessel of Lost Souls
_SOULMARK_MS = 5000
_SOULS_MAX = 5
_SOULS_MS = 120000              # the souls fade 2 min after the last one taken
_RELEASE_COOLDOWN_MS = 60000
_RELEASE_RANGE = 40.0
_SOUL_BOLT_POTENCY = 100.0
# Ill-gotten Coin
_COIN_MS = 15000
_COIN_RATING = 100

# --- Vessel of Lost Souls (Zum'rah, trinket, Equip and Use) ----------------------------------------------------------

soul_bolt_213814 = spell(
    id=213814, name='Soul Bolt', school=School.SHADOW, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=kit.PAYOUT_RANGE, duration_ms=0,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_potency=_SOUL_BOLT_POTENCY, potency_kind='direct',
                    rebase_exempt=True,  # a flat amount per item level (user rule 2026-12-10)
                    time_basis_ms=kit.PAYOUT_MS, implicit_target_a=kit.TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=_ICON_DRAIN_SOUL,
    notes="Zul'Farrak list, Vessel of Lost Souls: one released soul, cast by the wearer (triggered) once per soul "
          'from spell_zf_item_vessel_of_lost_souls. Shadow, base potency 100 only, rebase exempt, T 1.5 s: about 268 '
          'a soul at level 60 on the Heroic tier, about 1,338 for 5; the tier copies scale it. DefenseType MAGIC, '
          'ALWAYS_HIT, NO_REFLECTION, SUPPRESS_CASTER_PROCS. Look: stock Ribbon of Souls 22821 (SV 4341), Drain Soul '
          'icon 113.',
    raw_overrides=kit.payout_raw('Strikes the enemy with a lost soul for {pot1} Shadow damage.',
                                 SpellVisualID_1=_SV_RIBBON_OF_SOULS),
)

lost_soul_213812 = spell(
    id=213812, name='Lost Soul', school=School.SHADOW, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=_SOULS_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, implicit_target_a=kit.TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_SOULSTONE,
    notes="Zul'Farrak list, Vessel of Lost Souls: the souls held, a visible stacking buff on the wearer "
          '(CumulativeAura 5), cast by the wearer (triggered) from spell_zf_item_vessel_soulmark when a marked enemy '
          'dies. 2 min, each soul refreshing it (a design call: the souls fade 2 min after the last one). The Use '
          'needs it (CasterAuraSpell) and spends every stack. One spell for every tier (no text names its id; it '
          'carries no number). SUPPRESS_CASTER_PROCS.',
    raw_overrides=kit.raw('Lost souls held in the vessel.', 'Lost souls held in the vessel.', spell_level=1,
                          CumulativeAura=_SOULS_MAX, AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS),
)

soulmark_213811 = spell(
    id=213811, name='Soulmark', school=School.SHADOW, attributes=kit.ATTR0_AURA_IS_DEBUFF, cast_time_ms=0,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=kit.PAYOUT_RANGE,
    duration_ms=_SOULMARK_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY,
                    implicit_target_a=kit.TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=_ICON_DRAIN_SOUL,
    notes="Zul'Farrak list, Vessel of Lost Souls: the mark, a 5 s debuff the wearer's damage puts on the enemy hit "
          '(triggered by 213810), each hit refreshing it. spell_zf_item_vessel_soulmark: when it ends by the death '
          'of the enemy, the wearer is alive and still wears the vessel (213810), and the enemy was worth a soul '
          '(it yields experience or honor, or it is a creature that is not a critter, a totem or a player\'s '
          'minion), the wearer takes a Lost Soul (213812). No damage, no threat (DUMMY). AURA_IS_DEBUFF, '
          'NO_CAST_LOG, ALWAYS_HIT, SUPPRESS_CASTER_PROCS, NO_REFLECTION.',
    raw_overrides=kit.raw('Marked by the Vessel of Lost Souls.', 'Marked: if it dies, the vessel takes its soul.',
                          spell_level=1, DefenseType=kit.DMG_CLASS_NONE, AttributesEx=kit.ATTR1_NO_REFLECTION,
                          AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS | kit.ATTR3_ALWAYS_HIT,
                          AttributesEx4=kit.ATTR4_NO_CAST_LOG),
)

vessel_of_lost_souls_213810 = kit.equip_aura(
    213810, 'Vessel of Lost Souls', School.SHADOW,
    [Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PROC_TRIGGER_SPELL, trigger_spell=soulmark_213811.id,
            implicit_target_a=kit.TARGET_UNIT_CASTER)],
    'Your damage marks the enemy for $213811d. When a marked enemy dies, or you kill an enemy, the vessel takes its '
    f'soul, holding up to {_SOULS_MAX}.',
    _ICON_DRAIN_SOUL,
    "Zul'Farrak list, Vessel of Lost Souls (Zum'rah, trinket), the Equip (dps trinket effects, user pick A): a passive "
    'PROC_TRIGGER_SPELL aura that marks the enemy hit (213811). spell_proc: landed weapon swings and abilities, '
    'harmful spells and periodic ticks (0x51154), damage type, hit phase, normal or critical, 100% (a mark is no '
    'payout; refreshing it costs nothing), plus kills (PROC_FLAG_KILL, 0x2; review L4). A killing hit marks '
    'nothing (the procs run after the damage, so the mark is cast at a dead enemy), so '
    'spell_zf_item_vessel_of_lost_souls_equip takes the soul on a kill proc itself: the killing blow, the kill of the '
    'wearer\'s pet or totem and a KillCredit assist (Unit::Kill and KillCredit.cpp raise the kill proc for each), '
    'when the enemy carries no live Soulmark of the wearer\'s (that one gives its soul at the death) and was worth a '
    'soul. Not tier scaled (no number in it: the souls\' worth '
    'lives in the Use\'s Soul Bolt); every tier\'s item carries this one spell. Item auras get no Proc Chance.',
    proc_type_mask=kit.ALL_DAMAGE | kit.PROC_FLAG_KILL, proc_chance=100,
)
procs_on(vessel_of_lost_souls_213810, proc_flags=kit.ALL_DAMAGE | kit.PROC_FLAG_KILL,
         spell_type_mask=kit.PROC_SPELL_TYPE_DAMAGE, spell_phase_mask=kit.PROC_SPELL_PHASE_HIT,
         hit_mask=kit.PROC_HIT_NORMAL_OR_CRITICAL, chance=100.0)

release_souls_213813 = spell(
    id=213813, name='Release Souls', school=School.SHADOW, cast_time_ms=0, cooldown_ms=_RELEASE_COOLDOWN_MS,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=_RELEASE_RANGE, duration_ms=0,
    effects=[Effect(type=EffectType.DUMMY, implicit_target_a=kit.TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=_ICON_DRAIN_SOUL,
    notes="Zul'Farrak list, Vessel of Lost Souls, the Use: 1 min cooldown, off the GCD, 40 yd, on an enemy. It needs "
          'a soul (CasterAuraSpell 213812: the client and the server refuse it with none). '
          'spell_zf_item_vessel_of_lost_souls: CheckCast refuses a target a payout may not reach; on the hit it '
          'reads the Lost Soul stacks, removes them and casts the tier\'s Soul Bolt once per soul. An enemy Use with '
          'an explicit target: the bots\' "use trinket" presses it at their target (playerbots b231cf67). '
          'scale="budget": the copy carries its own Soul Bolt. ALWAYS_HIT and NO_REFLECTION (review L2: a reflected '
          'or missed release would spend the souls or the cooldown for nothing; immunity is still checked first), '
          'SUPPRESS_CASTER_PROCS.',
    raw_overrides=kit.use_raw('Release the lost souls held in the vessel at the enemy, each striking it for '
                              + pot_text(soul_bolt_213814) + ' Shadow damage.',
                              CasterAuraSpell=lost_soul_213812.id, SpellVisualID_1=_SV_RIBBON_OF_SOULS,
                              DefenseType=kit.DMG_CLASS_MAGIC, AttributesEx=kit.ATTR1_NO_REFLECTION,
                              AttributesEx3=kit.ATTR3_ALWAYS_HIT),
)
scripted_by(release_souls_213813, 'spell_zf_item_vessel_of_lost_souls')
scripted_by(soulmark_213811, 'spell_zf_item_vessel_soulmark')
scripted_by(vessel_of_lost_souls_213810, 'spell_zf_item_vessel_of_lost_souls_equip')

# --- Ill-gotten Coin (Sandfury Executioner / Bly, trinket, Use) ------------------------------------------------------

tails_213816 = spell(
    id=213816, name='Tails', school=School.NORMAL, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=_COIN_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_RATING, base_points=_COIN_RATING - 1,
                    misc_value=kit.HASTE_RATING_MASK, implicit_target_a=kit.TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_COIN,
    notes="Zul'Farrak list, Ill-gotten Coin: tails, cast by the wearer on itself (triggered) by "
          'spell_zf_item_ill_gotten_coin in place of heads, half the time. Haste rating +100 (MOD_RATING melee, '
          'ranged and spell haste, BasePoints 99 + DieSides 1) for 15 s; on the secondary curve, so each tier\'s '
          'copy takes the secondary-curve ratio. SUPPRESS_CASTER_PROCS.',
    raw_overrides=kit.raw('Increases your haste rating by $s1 for $d.', 'Haste rating increased by $s1.',
                          spell_level=1, SpellVisualID_1=_SV_COIN, AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS),
)

ill_gotten_coin_213815 = spell(
    id=213815, name='Heads', school=School.NORMAL, cast_time_ms=0, cooldown_ms=kit.ITEM_USE_COOLDOWN_MS,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=_COIN_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_RATING, base_points=_COIN_RATING - 1,
                    misc_value=kit.CRIT_RATING_MASK, implicit_target_a=kit.TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_COIN,
    notes="Zul'Farrak list, Ill-gotten Coin (Bly, trinket), the Use (dps trinket effects, user pick A): 2 min "
          'cooldown, off the GCD, flips the coin. Heads (this spell): critical strike rating +100 for 15 s (MOD_RATING '
          'melee, ranged and spell crit). spell_zf_item_ill_gotten_coin: on a 50% roll the hit is tails instead, '
          'PreventHitAura and cast the tier\'s 213816 (haste rating +100, 15 s). Both on the secondary curve: each '
          'tier\'s copy takes the secondary-curve ratio. The text names $213816, so the tier copies carry their own '
          'tails. A positive self aura: the bots\' "use trinket" presses it. SUPPRESS_CASTER_PROCS.',
    raw_overrides=kit.use_raw('Flip the coin. Heads: your critical strike rating is increased by $s1 for $d. Tails: '
                              'your haste rating is increased by $213816s1 for $213816d.',
                              'Critical strike rating increased by $s1.', SpellVisualID_1=_SV_COIN),
)
scripted_by(ill_gotten_coin_213815, 'spell_zf_item_ill_gotten_coin')
