"""
The Sunken Temple hard mode item effects (the Sunken Temple gear stage, STG-HM; HANDOFF section 4.3; designer text:
docs/dungeons/sunken-temple-rework.md ## Loot, the two hard mode lists): the Shade of Eranikus, Wake the Dreamer's three
(The Dreamer's Lid, Waking Nightmare, Shroud of the Green Flight) and Atal'alarion, The Wardens Return's four (Seal of
the First Chain, Band of the Banished, Jailer's Torc, Bloodletter's Fetish). The items are sunken_temple_hard_mode.py;
the list effects are sunken_temple_effects.py (STG-FX).

Every damage and absorb number is potency (user rule: everything on potency), so nothing in the scripts sizes a hit.
Damage is a flat number per item level (G12 A: base potency only, rebase exempt): the whelp's bolt, the Seal's lash and
the Fetish's bleed; Jailer's Torc's ward is a healer effect on spell power potency (absorb kind, the heal rule). Those
four effects grow with the item level and are `scale="budget"` on their items: the hard mode ladder's 71 tier carries
the declared spells, the 81 / 91 / 101 tiers their own copies (lib/item_spell_copies.py), and a script casts its tier's
copy (TierSpell, ItemSpellCopies::Resolve). A percent never grows (G22 A): the Lid's cut and raise, the Shroud's and the
Band's cuts, the thresholds and the Seal's step are the same on every tier, so the Lid, the Shroud and the Band carry
one spell family for every tier (no copies; the Lid's one Use has one shared cooldown). The scripts are
modules/mod-dungeon-bosses src/SunkenTemple/sunken_temple_hard_mode_items.cpp (ids mirrored in
SunkenTempleHardModeItemsLogic.h; the shared rules in SunkenTempleItemsCommon.h, the engine glue and the helper engine
in SunkenTempleItemsEngine.h, both STG-FX's). One look-only helper (source/npcs/sunken_temple/hard_mode_items.py):
Waking Nightmare's whelp (301386, G14 A).

Ids: the `sunken_temple_items` reservation (source/ids.yaml), hard mode slice 223140-223179; this file 223140-223158,
223159-223179 spare; creature 301386 (the HM slice).

  223140  The Dreamer's Lid        Use (G21 A; 2 min, off the GCD, one spell for every tier): 2 sec on the wearer,
                                   effect 1 damage taken -90% (every school), effect 2 a self stun (the sleep: no
                                   mechanic, so no diminishing return and nothing breaks it). NO_AURA_CANCEL.
                                   spell_sunk_item_the_dreamers_lid: when the sleep runs out (expired only) the
                                   wearer's event queue casts 223141 on the wearer, if alive and still there.
  223141  Wide Awake               10 sec on the wearer: damage done +45% (every school) and healing done +45%.
  223142  Waking Nightmare         Equip (G14 A): PROC_TRIGGER_SPELL naming 223143. Landed harmful magic and none class
                                   spells (0x11000), damage type, hit phase (U12 A), 20%, 20 sec internal cooldown
                                   (longer than the whelp's 10 sec). spell_sunk_item_waking_nightmare: one roll per
                                   cast, the payout rule; the proc casts the tier's 223143 on the wearer and calls the
                                   whelp.
  223143  Waking Nightmare         the whelp's clock on the wearer: 10 sec, a PERIODIC_DUMMY every 2 sec (5 bolts).
                                   spell_sunk_item_waking_nightmare_whelp holds the whelp (301386); each tick the whelp
                                   shows its bolt (223145) and the wearer casts the tier's 223144 at the wearer's
                                   current target (re-found each tick; FX's helper engine).
  223144  Nightmare Bolt           Shadow, base potency 210 direct, each bolt.
  223145  Nightmare Bolt           the bolt's look, cast by the whelp at the target (a DUMMY; Shadow Bolt 686's
                                   missile). One spell for every tier.
  223146  Shroud of the Green Flight
                                   Equip: a passive DUMMY aura, amount 33 = the health threshold in percent. Any
                                   damage taken, TRIGGERED_CAN_PROC, 100%, no phase mask.
                                   spell_sunk_item_shroud_of_the_green_flight: the wearer alive and below 33% after the
                                   hit, and no Dream Spent (223148); then 223148 and 223147 on the wearer.
  223147  Fade into the Dream      3 sec on the wearer: damage taken -80% (every school).
  223148  Dream Spent              120 sec on the wearer (the "once every 2 min"): a visible debuff marker.
  223149  Seal of the First Chain  Equip (G19 A): PROC_TRIGGER_SPELL -> 223150. Landed attacks and damaging spells
                                   (0x11154), damage type, hit phase, 20%, 3 sec internal cooldown.
                                   spell_sunk_item_seal_of_the_first_chain: one roll per cast, the payout rule; after
                                   the lash the wearer gains a stack of the tier's 223151.
  223150  Lash of the First Chain  effect 1 Physical, base potency 70 direct (armor applies); effect 2 a 1 sec DUMMY
                                   on the enemy that draws the chain (a beam). spell_sunk_item_lash_of_the_first_chain:
                                   the hit is raised by the wearer's First Chain stacks at the cast (+50% a stack).
  223151  First Chain              10 sec on the wearer, a DUMMY amount 50 = the step in percent, up to 3 stacks; each
                                   lash adds one and refreshes the 10 sec.
  223152  Band of the Banished     Equip (G20 A): as the Shroud's, amount 33.
                                   spell_sunk_item_band_of_the_banished (the Shroud's class): 223154 and 223153.
  223153  Unbound                  6 sec on the wearer: damage taken -40% (every school).
  223154  Bound Again              120 sec on the wearer: the Band's own lockout (G20 A: a wearer of both gets both).
  223155  Jailer's Torc            Equip (G8 A): PROC_TRIGGER_SPELL -> 223156. Landed positive magic and none class
                                   spells (0x4400), heal or no-heal type, hit phase, 20%, 10 sec internal cooldown.
                                   spell_sunk_item_jailers_torc: the helpful-spell and ally rules, one roll per cast.
  223156  Jailer's Ward            10 sec on the ally: SCHOOL_ABSORB every school, spell power potency 40 (absorb).
                                   spell_sunk_item_jailers_ward adds the spell power (the engine adds none to an
                                   absorb). One per ally and wearer: a new ward refreshes it at full.
  223157  Bloodletter's Fetish     Equip (G18 A): PROC_TRIGGER_SPELL -> 223158. Landed attacks and damaging spells
                                   (0x11154), damage type, hit phase, critical only, 100%, 6 sec internal cooldown.
                                   spell_sunk_item_bloodletters_fetish: one check per cast, the payout rule.
  223158  Bloodletting             Physical bleed (no armor on ticks), base potency 50 a tick, a tick every 2 sec for
                                   6 sec; no stacks: a new crit refreshes it ("it does not stack").
  223159-223179  spare

**Sizing** (the Zul'Gurub hard mode method, G-1 C, as Maraudon's, Razorfen Downs', Blackfathom Deeps' and Razorfen
Kraul's): an effect is worth HARD_MODE_EFFECT_BUDGET (1.5) times the stat budget the 0.7 effect discount took off its
item: 0.3 x the 71 Epic item's full stat points (79.66 x the slot multiplier: 1.0 for the staff, 0.5625 for the
trinket, the cloak, the rings and the necks) x 0.1% of output a point. So 2.0% of output on the minor slots (about 54
DPS of 2,700, about 81 HPS of 4,000) and 3.6% on the staff (about 97 DPS). A rebase exempt base potency point is about
2.55 a direct hit at level 60 and 3.57 a 2 sec tick; a spell power absorb potency point about 32.5 at 1,160 spell power.
Attempts: 2/3 damaging casts a second, 1.3 landed melee hits a second (the reference for "attacks and damaging spells",
the Maraudon Khan precedent), 0.65 landed helpful spells a second, a 20% crit chance (the Rimeblade's).
- The Dreamer's Lid: 2 sec asleep (2 sec of output lost) then +45% for 10 sec, every 2 min: (45 x 10 - 100 x 2) / 120
  = 2.08% of output, 1.03 times the budget (the 90% cut is not counted; the HANDOFF's 15% start would lose output).
- Waking Nightmare: a whelp every 20 + 1 / (0.2 x 2/3) = 27.5 sec, 5 bolts of about 535 (potency 210): about 97 DPS.
- Shroud of the Green Flight: 80% less for 3 sec once every 2 min is 2.0% of the damage taken if it rings every
  lockout (the Bond of Stone measure); the HANDOFF's 50% start reads 0.62 of the budget.
- Seal of the First Chain: a lash every 3 + 1 / (0.2 x 1.3) = 6.85 sec; the next lash lands within 10 sec 84% of the
  time, so the lashes average 2.06 times the first (the stacks' steady state: 16% at 100%, 14% at 150%, 11% at 200%,
  59% at 250%): about 178 before armor (potency 70) x 2.06 / 6.85 = 54 DPS.
- Band of the Banished: 40% less for 6 sec once every 2 min, 2.0% of the damage taken (the HANDOFF's 30% start: 0.75).
- Jailer's Torc: a ward every 10 + 1 / (0.2 x 0.65) = 17.7 sec, about 1,450 at 1,160 spell power (potency 40: 1,300
  from spell power, 145 from the level): about 82 HPS if every ward is spent.
- Bloodletter's Fetish: a bleed every 6 + 1 / (0.2 x 1.3) = 9.85 sec (the cooldown equals the bleed, so a bleed never
  overlaps the next), 3 ticks of about 178 (potency 50): about 54 DPS; a caster (2/3 casts a second) about 40.
The numbers are in the STAGE-STG-HM report; lib/test_sunken_temple_hard_mode_items.py recomputes them from the data.

Rules (HANDOFF section 4): damage reaches enemies already in combat only, never one under a crowd control damage
breaks, never a player side unit; the whelp's target is found again each tick (FX's helper engine) and the whelp must
see it; the ward reaches the wearer's group or raid members only, alive, never hostile or charmed; a cast rolls once
(the scripts' CastStamp, filters first, then the roll); every payout carries SUPPRESS_CASTER_PROCS; item auras get no
Proc Chance; the wearer's own spells only, never an item's. Nothing is cast inside an aura removal: the Lid's raise
waits on the wearer's event queue (build LESSONS K1). The Physical payouts: the lash is a direct melee class hit, so it
would consume the Haunted set's Haunting Mark: SunkenTempleHardModeItems::IsItemSpell is there for INT's skip in
haunted_set_bonuses.cpp (report, shared-file request); the Fetish's bleed is periodic and never reaches that hook.
Name twins (allowed; nothing shared with the build): Waking Nightmare (the Shade's cast 66552 vs the staff), Nightmare
Whelp (the brood vs the staff's helper, display 621 both), Unbound (Atal'alarion's buff vs the Band's), the First
Chain (Chain of the Atal'ai vs the Seal; the build's Spear Chain Beam 56379 is not borrowed), Bloodletter's (RFK's
Bloodletter's Throwing Knives vs the Fetish). None of the looks were checked in game.
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.registry import pot_text, procs_on, scripted_by, spell

from source.items import dps_trinket_kit as kit

# Implicit targets (SharedDefines.h Targets) the kit does not name
_TARGET_UNIT_TARGET_ALLY = 21

_ATTR0_AURA_IS_DEBUFF = 0x04000000
_ATTR0_NO_IMMUNITIES = 0x20000000
_ATTR0_NO_AURA_CANCEL = 0x80000000
_SCHOOL_MASK_ALL = 127
_MECHANIC_BLEED = 15

# spell_proc (SpellMgr.h) the kit does not name
_PROC_FLAG_TAKEN_DAMAGE = 0x00100000
_PROC_FLAG_DONE_SPELL_NONE_DMG_CLASS_POS = 0x00000400
_PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_POS = 0x00004000
_PROC_SPELL_TYPE_HEAL = 0x2
# "Your attacks and damaging spells" (the Dud Detonator's 0x11154): landed harmful magic and none class spells and melee
# and ranged swings and abilities; the damage type keeps hits that deal damage (U12 A).
_ATTACKS_AND_DAMAGING_SPELLS = kit.HARMFUL_SPELLS | kit.WEAPON_HITS
# "Your helpful spells" (Systems.md section 5, G8 A): landed positive magic and none class spells, no periodic tick
# (0x4400, the healer trinkets' mask); a heal lands with a heal, a buff or a heal over time's application with none.
_HELPFUL_SPELLS = _PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_POS | _PROC_FLAG_DONE_SPELL_NONE_DMG_CLASS_POS
_HELPFUL_TYPES = _PROC_SPELL_TYPE_HEAL | kit.PROC_SPELL_TYPE_NO_DMG_HEAL

# Stock looks and icons, read from the client Spell.dbc by spell 2026-12-18 (none checked in game yet).
_SV_DREAMLESS_SLEEP = 3859      # Dreamless Sleep 15822 (a sleep on the drinker; not the build's Sleep 700, SV 87)
_ICON_SLEEP = 44                # Dreamless Sleep 15822 / Sleep 700
_ICON_DREAMWALKERS_RAGE = 3088  # Dreamwalker's Rage 71189 (the raise; not the build's Dream State 70766)
_ICON_NIGHTMARE = 2121          # Nightmare 48319 (the staff and the whelp's clock)
_SV_SHADOW_BOLT = 64            # Shadow Bolt 686: a shadow missile (the whelp's bolt)
_ICON_SHADOW_BOLT = 213         # Shadow Bolt 686
_SHADOW_BOLT_SPEED = 20.0       # 686's missile speed
_SV_FADE = 72                   # Fade 586: the wearer fades (the Shroud's cut)
_ICON_FADE = 331                # Fade 586
_ICON_NIGHTMARE_POLLEN = 2164   # Nightmare Pollen 28721 (the Shroud's lockout)
_SV_PRISON_CHAINS = 10270       # Evanor's Prison Chains 45940: "Chain beam, cosmetic" (not the build's 56379, SV 12293)
_ICON_ARCANE_CHAINS = 2126      # Evanor's Prison Chains 45940
_ICON_CHAINS_OF_ICE = 180       # Chains of Ice 45524 (the step and the Band's lockout)
_SV_UNSHACKLED = 7278           # Unshackled! 55085: a wolvar breaking his shackles (the Band's Unbound)
_ICON_UNSHACKLED = 2850         # Unshackled! 55085
_SV_ARCANE_BARRIER = 5793       # Arcane Barrier 36481: a barrier around the ally (the Torc's ward)
_ICON_ARCANE_BARRIER = 2294     # Arcane Barrier 36481
_SV_DEEP_WOUNDS = 121           # Deep Wounds 12721: a crit's bleed (not the build's Rend Flesh 3147, SV 110)
_ICON_DEEP_WOUNDS = 243         # Deep Wounds 12721

# G-1 C (Zul'Gurub, user 2026-12-03): every hard mode effect is worth 1.5 times the stat budget its 0.7 discount
# removed (module docstring, Sizing).
HARD_MODE_EFFECT_BUDGET = 1.5

# The Dreamer's Lid (G21 A, G22 A)
_LID_COOLDOWN_MS = 120000               # the HANDOFF: "2 min cooldown"
_LID_SLEEP_MS = 2000                    # the doc: "you sleep for 2 sec"
_LID_CUT_PCT = 90                       # the Shade's own number (HANDOFF 4.3)
_AWAKE_MS = 10000                       # the doc: "for 10 sec"
_AWAKE_PCT = 45                         # module docstring, Sizing (the HANDOFF's 15% start loses output)
# Waking Nightmare (G14 A)
_NIGHTMARE_CHANCE, _NIGHTMARE_ICD_MS = 20.0, 20000  # the internal cooldown longer than the whelp's 10 sec
_WHELP_MS, _WHELP_TICK_MS = 10000, 2000             # the doc: "every 2 sec for 10 sec"
_BOLT_POTENCY = 210.0                               # direct, flat, each bolt: about 535 at level 60 on the 71 tier
# Shroud of the Green Flight and Band of the Banished (G20 A, G22 A)
_THRESHOLD_PCT = 33                     # the doc: "below a third of your health"
_LOCKOUT_MS = 120000                    # the doc: "Once every 2 min"
_FADE_MS, _FADE_CUT_PCT = 3000, 80      # the doc: "for 3 sec"; module docstring, Sizing (the HANDOFF's start 50%)
_UNBOUND_MS, _UNBOUND_CUT_PCT = 6000, 40  # the doc: "for 6 sec"; module docstring, Sizing (the HANDOFF's start 30%)
# Seal of the First Chain (G19 A)
_SEAL_CHANCE, _SEAL_ICD_MS = 20.0, 3000
_LASH_POTENCY = 70.0                    # direct, flat: about 178 at level 60 on the 71 tier before armor
_LASH_BEAM_MS = 1000                    # the chain's beam
_STEP_MS = 10000                        # the doc: "within 10 sec of the last"
_STEP_PCT = 50                          # G19 A: +50% a step
_STEP_STACKS = 3                        # the doc: "three steps at most"
# Jailer's Torc (G8 A)
_TORC_CHANCE, _TORC_ICD_MS = 20.0, 10000
_WARD_MS = 10000                        # the doc: "for 10 sec"
_WARD_POTENCY = 40.0                    # spell power potency (absorb): about 1,450 at 1,160 spell power
# Bloodletter's Fetish (G18 A)
_FETISH_ICD_MS = 6000                   # equal to the bleed: one bleed never overlaps the next (Sizing)
_BLEED_MS, _BLEED_TICK_MS = 6000, 2000  # the doc: "over 6 sec"; a tick every 2 sec
_BLEED_POTENCY = 50.0                   # a tick, flat: about 178


def _proc_trigger(trigger_spell: int) -> Effect:
    """A PROC_TRIGGER_SPELL aura on the wearer: the engine casts `trigger_spell` (the tier's copy) at the proc's
    target (the enemy hit or the ally helped)."""
    return Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PROC_TRIGGER_SPELL, trigger_spell=trigger_spell,
                  implicit_target_a=kit.TARGET_UNIT_CASTER)


def _hit_proc(equip, flags: int, chance: float, cooldown_ms: int, hit_mask: int = kit.PROC_HIT_NORMAL_OR_CRITICAL):
    """A landed hit proc row: `flags`, damage type, hit phase, `hit_mask`, a flat chance, an internal cooldown."""
    procs_on(equip, proc_flags=flags, spell_type_mask=kit.PROC_SPELL_TYPE_DAMAGE,
             spell_phase_mask=kit.PROC_SPELL_PHASE_HIT, hit_mask=hit_mask, chance=chance, cooldown_ms=cooldown_ms)


def _damage_taken_cut(spell_id: int, name: str, duration_ms: int, cut_pct: int, sv: int, icon: int, aura_desc: str,
                      notes: str) -> object:
    """A visible buff on the wearer: damage taken -`cut_pct`% from every school (the same on every tier, G22 A)."""
    return spell(
        id=spell_id, name=name, school=School.NATURE, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
        mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=duration_ms,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_TAKEN,
                        base_points=-(cut_pct + 1), misc_value=_SCHOOL_MASK_ALL,
                        implicit_target_a=kit.TARGET_UNIT_CASTER)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit.raw('Reduces damage taken by $s1% for $d.', aura_desc, spell_level=1, SpellVisualID_1=sv,
                              AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS),
    )


def _lockout(spell_id: int, name: str, item: str, icon: int, notes: str) -> object:
    """The visible 2 min lockout debuff ("Once every 2 min"): one spell for every tier (no text names its id)."""
    return spell(
        id=spell_id, name=name, school=School.NATURE,
        attributes=_ATTR0_AURA_IS_DEBUFF | _ATTR0_NO_IMMUNITIES | _ATTR0_NO_AURA_CANCEL, cast_time_ms=0,
        cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
        duration_ms=_LOCKOUT_MS,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY,
                        implicit_target_a=kit.TARGET_UNIT_CASTER)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit.raw(f'Your {item} cannot protect you.', f'Your {item} cannot protect you.', spell_level=1,
                              AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS),
    )


def _below_a_third(spell_id: int, name: str, desc: str, icon: int, notes: str) -> object:
    """A passive DUMMY Equip, effect 1 amount = the health threshold in percent (the BFD Cloak of Dark Protection's
    shape), with an explicit TAKEN_DAMAGE row: any damage taken, TRIGGERED_CAN_PROC, 100%, no phase mask."""
    equip = spell(
        id=spell_id, name=name, school=School.NATURE, attributes=kit.ATTR0_PASSIVE, cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=-1,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=_THRESHOLD_PCT - 1,
                        implicit_target_a=kit.TARGET_UNIT_CASTER)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit.raw(desc, ProcTypeMask=_PROC_FLAG_TAKEN_DAMAGE, ProcChance=100),
    )
    procs_on(equip, proc_flags=_PROC_FLAG_TAKEN_DAMAGE, attributes_mask=kit.PROC_ATTR_TRIGGERED_CAN_PROC, chance=100.0)
    return equip


_BELOW_A_THIRD_NOTES = (
    'spell_proc: any damage taken (0x100000: melee, spells and periodic ticks), TRIGGERED_CAN_PROC (a boss\'s '
    'triggered spell counts), 100%, no internal cooldown in spell_proc (the lockout carries it, 120 s) and no '
    'SpellPhaseMask (taken flags sit outside REQ_SPELL_PHASE_PROC_FLAG_MASK; Dire Maul R m1). The script (one class '
    'for the Shroud and the Band, each with its own cut and lockout): the wearer alive and below 33% of its health '
    'after the hit (the proc runs after the damage, so that hit is not cut; a killing blow never fires it; a wearer '
    'already below a third when the lockout ends is caught by the next hit), and its own lockout not up; then the '
    'wearer gets the lockout and the cut. Item auras get no Proc Chance. Nothing grows (G22 A): one spell for every '
    'tier. Bots: passive.')

# =====================================================================================================================
# Shade of Eranikus, Wake the Dreamer (hard mode)

# --- The Dreamer's Lid (trinket, Intellect, Cooldown Haste, Use) -----------------------------------------------------

wide_awake_223141 = spell(
    id=223141, name='Wide Awake', school=School.NATURE, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=_AWAKE_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_DONE, base_points=_AWAKE_PCT - 1,
                    misc_value=_SCHOOL_MASK_ALL, implicit_target_a=kit.TARGET_UNIT_CASTER),
             Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_HEALING_DONE_PERCENT,
                    base_points=_AWAKE_PCT - 1, implicit_target_a=kit.TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_DREAMWALKERS_RAGE,
    notes='Sunken Temple hard mode, The Dreamer\'s Lid: the raise, cast by the wearer on itself (triggered) from its '
          'event queue when the Lid\'s sleep runs out (spell_sunk_item_the_dreamers_lid). 10 s: effect 1 damage done '
          '+45% in every school (MOD_DAMAGE_PERCENT_DONE, mask 127: Physical included), effect 2 healing done +45% '
          '(MOD_HEALING_DONE_PERCENT); BasePoints 44 + DieSides 1 each. The same on every tier (G22 A): one spell. A '
          'percent done modifier: it multiplies with the wearer\'s other ones (Systems.md section 7). Visible, '
          'positive, no dispel type. Sized against the 2 s asleep (module docstring, Sizing). SUPPRESS_CASTER_PROCS. '
          'No look of its own (the buff icon: stock Dreamwalker\'s Rage 71189\'s 3088).',
    raw_overrides=kit.raw('Increases damage and healing done by $s1% for $d.', 'Damage and healing done increased by '
                          '$s1%.', spell_level=1, AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS),
)

the_dreamers_lid_223140 = spell(
    id=223140, name="The Dreamer's Lid", school=School.NATURE, attributes=_ATTR0_NO_AURA_CANCEL, cast_time_ms=0,
    cooldown_ms=_LID_COOLDOWN_MS, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=_LID_SLEEP_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_TAKEN,
                    base_points=-(_LID_CUT_PCT + 1), misc_value=_SCHOOL_MASK_ALL,
                    implicit_target_a=kit.TARGET_UNIT_CASTER),
             Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_STUN,
                    implicit_target_a=kit.TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_SLEEP,
    notes='Sunken Temple hard mode, The Dreamer\'s Lid (the Shade of Eranikus, Wake the Dreamer; trinket, Intellect, '
          'Cooldown Haste), the Use (G21 A): 2 min cooldown, off the GCD (StartRecoveryCategory 0; Cooldown Haste '
          'never touches an item\'s cooldown). 2 s on the wearer: effect 1 damage taken -90% in every school '
          '(MOD_DAMAGE_PERCENT_TAKEN, BasePoints -91 + DieSides 1; the Shade\'s own number), effect 2 the sleep, a '
          'self MOD_STUN: the wearer cannot act or move; it has no mechanic (Mechanic 0), so no immunity, no break '
          'and no diminishing return touch it, damage never wakes it (a stun has no damage interrupt flag), and it '
          'never prevents a death (the cut is 90%, never 100%). It is its own 2 s aura, so it never lengthens another '
          'crowd control (a boss\'s stun runs its own clock). NO_AURA_CANCEL: the wearer cannot right-click it away. '
          'spell_sunk_item_the_dreamers_lid: when the aura runs out (expired: not at a death, not dispelled) the '
          'wearer\'s event queue casts 223141 (+45% damage and healing done for 10 s) on the wearer if it is alive '
          'and still on that map and instance (build LESSONS K1: never inside the removal). SpellInfo::IsPositive: '
          'no AURA_IS_DEBUFF, a negative damage taken amount, and a MOD_STUN that is not a lone first effect '
          '(SpellInfo::_IsPositiveEffect: only a single stun aura spell reads negative), both on the caster: positive, '
          'so the bots\' "use trinket" presses it; a damage taken cut reads as a defensive effect there '
          '(IsDefensiveTankEffect), so a bot presses it at low health (STAGE-STG-HM report, HM-Q1). A positive spell '
          'gets no diminishing group (GetDiminishingReturnsGroupForSpell). One spell for every tier (G22 A, the '
          'HANDOFF: "one spell family, one shared cooldown"). No dispel type. SUPPRESS_CASTER_PROCS. Look: stock '
          'Dreamless Sleep 15822 (SV 3859, icon 44); not the build\'s Sleep 700 (SV 87) or Dream Cloud 70876.',
    raw_overrides=kit.use_raw('You fall asleep for $d, taking $s1% less damage. When you wake, your damage and '
                              'healing done are increased by $223141s1% for $223141d.',
                              'Asleep. Damage taken reduced by $s1%.', spell_level=1,
                              SpellVisualID_1=_SV_DREAMLESS_SLEEP),
)
scripted_by(the_dreamers_lid_223140, 'spell_sunk_item_the_dreamers_lid')

# --- Waking Nightmare (staff, Intellect, Crit, Equip) ----------------------------------------------------------------

nightmare_bolt_look_223145 = spell(
    id=223145, name='Nightmare Bolt', school=School.SHADOW, attributes=0x00000100,  # DO_NOT_LOG
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0,
    range_yards=kit.PAYOUT_RANGE, duration_ms=0,
    effects=[Effect(type=EffectType.DUMMY, implicit_target_a=kit.TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_SHADOW_BOLT,
    notes='Sunken Temple hard mode, Waking Nightmare: the bolt\'s look, cast by the whelp (301386) at the target each '
          'tick (spell_sunk_item_waking_nightmare_whelp, through SunkenTempleItemsEngine::StrikeWithHelper). A DUMMY '
          'on the target (TARGET_UNIT_TARGET_ANY: the whelp is friendly to all, so no hostile target check), nothing '
          'else: the damage is the wearer\'s 223144. One spell for every tier (no text names it, so no tier copies '
          'it). Look: stock Shadow Bolt 686 (SV 64, a shadow missile, Speed 20, icon 213). SUPPRESS_CASTER_PROCS.',
    raw_overrides=kit.raw(SpellVisualID_1=_SV_SHADOW_BOLT, Speed=_SHADOW_BOLT_SPEED,
                          AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS),
)

nightmare_bolt_223144 = spell(
    id=223144, name='Nightmare Bolt', school=School.SHADOW, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=kit.PAYOUT_RANGE, duration_ms=0,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_potency=_BOLT_POTENCY, potency_kind='direct',
                    rebase_exempt=True,  # a flat amount per item level (G12 A)
                    time_basis_ms=kit.PAYOUT_MS, implicit_target_a=kit.TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=_ICON_SHADOW_BOLT,
    notes='Sunken Temple hard mode, Waking Nightmare: a bolt, cast by the wearer (triggered, from the whelp\'s clock '
          '223143) at the wearer\'s current target each tick. Shadow, base potency 210 only (rebase exempt, T 1.5 s: '
          'about 535 at level 60 on the 71 tier; G12 A); the tier copies scale it. Speed 20 (the look\'s), so the hit '
          'lands with the whelp\'s bolt; no look of its own (the whelp shows it), so nothing plays from the wearer. '
          'The payout is the wearer\'s spell (never the whelp\'s swing: the whelp deals nothing). A Shadow-immune '
          'enemy takes nothing (the engine\'s immunity). DefenseType MAGIC, ALWAYS_HIT, NO_REFLECTION, '
          'SUPPRESS_CASTER_PROCS (a bolt never calls another whelp).',
    raw_overrides=kit.payout_raw('Strikes the enemy for {pot1} Shadow damage.', Speed=_SHADOW_BOLT_SPEED),
)

waking_nightmare_whelp_223143 = spell(
    id=223143, name='Waking Nightmare', school=School.SHADOW, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=_WHELP_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DUMMY, amplitude=_WHELP_TICK_MS,
                    implicit_target_a=kit.TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_NIGHTMARE,
    notes='Sunken Temple hard mode, Waking Nightmare: the whelp\'s clock on the wearer, cast by the wearer on itself '
          'from spell_sunk_item_waking_nightmare when the staff procs. 10 s (the doc: "for 10 sec"), a PERIODIC_DUMMY '
          'every 2 s (5 bolts; a dummy: no haste on the ticks). spell_sunk_item_waking_nightmare_whelp holds the whelp '
          '(301386, a look, a timed summon beside the wearer that follows it; FX\'s SummonHelper); each tick '
          '(StrikeWithHelper), if the wearer is still on the map and instance it was called on and the whelp is '
          'there, the wearer\'s current target is found again (its selection, else the unit it attacks) and, if a '
          'payout may reach it (alive, in combat, no breakable crowd control, never player side) and the whelp can '
          'see it, the whelp shows its bolt (223145) and the wearer casts the tier\'s 223144 at it; else the tick '
          'strikes nothing. One whelp per wearer: a new call refreshes this aura and the old whelp fades (every '
          'Nightmare Whelp the wearer summoned is dismissed first). A visible buff (positive, no dispel type) that '
          'shows the whelp\'s time. The aura ends at the wearer\'s death or on its own; after a teleport '
          'the tick finds the whelp gone (map and instance check) and strikes nothing; the whelp fades on its own '
          'timer. The tier copies run the same script (TierSpell gives the copy\'s bolt). SUPPRESS_CASTER_PROCS.',
    raw_overrides=kit.raw('A Nightmare Whelp attacks your target.',
                          'A Nightmare Whelp attacks your target every $t1 sec.', spell_level=1,
                          AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS),
)
scripted_by(waking_nightmare_whelp_223143, 'spell_sunk_item_waking_nightmare_whelp')

waking_nightmare_223142 = kit.equip_aura(
    223142, 'Waking Nightmare', School.SHADOW, [_proc_trigger(waking_nightmare_whelp_223143.id)],
    'Your damaging spells have a chance to call a Nightmare Whelp that attacks your target for '
    + pot_text(nightmare_bolt_223144) + ' Shadow damage every $223143t1 sec for $223143d.',
    _ICON_NIGHTMARE,
    'Sunken Temple hard mode, Waking Nightmare (the Shade of Eranikus, Wake the Dreamer; staff, Intellect, Crit), the '
    'Equip (G14 A: a look-only whelp, FX\'s helper engine): a passive PROC_TRIGGER_SPELL aura naming the whelp\'s '
    'clock 223143. spell_proc: landed harmful magic and none class spells (0x11000: no periodic tick, no wand shot), '
    'damage type, hit phase (U12 A: a damage over time\'s application with no initial hit rolls nothing), normal or '
    'critical, 20%, 20 s internal cooldown (longer than the whelp\'s 10 s: one whelp every 27.5 s at 2/3 damaging '
    'casts a second, 5 bolts of about 535, about 97 damage a second). spell_sunk_item_waking_nightmare: the wearer\'s '
    'own spell (never an item\'s), the enemy hit alive, attackable, in combat, not under a crowd control damage breaks '
    'and never player side; one roll per cast (an Arcane Explosion rolls for its first such enemy; Blizzard\'s ticks '
    'are triggered casts and roll nothing). On the proc the script prevents the default cast, casts the tier\'s 223143 '
    'on the wearer itself and calls the whelp (one per wearer). Item auras get no Proc Chance. scale="budget": each '
    'tier above 71 carries its own Equip, proc row, clock and bolt. Bots: passive.',
    proc_type_mask=kit.HARMFUL_SPELLS, proc_chance=int(_NIGHTMARE_CHANCE),
)
_hit_proc(waking_nightmare_223142, kit.HARMFUL_SPELLS, _NIGHTMARE_CHANCE, _NIGHTMARE_ICD_MS)
scripted_by(waking_nightmare_223142, 'spell_sunk_item_waking_nightmare')

# --- Shroud of the Green Flight (cloak, Agility, Mastery, Equip) -----------------------------------------------------

fade_into_the_dream_223147 = _damage_taken_cut(
    223147, 'Fade into the Dream', _FADE_MS, _FADE_CUT_PCT, _SV_FADE, _ICON_FADE, 'Damage taken reduced by $s1%.',
    'Sunken Temple hard mode, Shroud of the Green Flight: the fade, cast by the wearer on itself (triggered) from '
    'spell_sunk_item_shroud_of_the_green_flight. 3 s, damage taken -80% in every school (MOD_DAMAGE_PERCENT_TAKEN, '
    'BasePoints -81 + DieSides 1; the HANDOFF\'s start was 50%: module docstring, Sizing). "Fade" is the look and the '
    'cut only: no threat drop, no stealth (HANDOFF 4.3). The same on every tier (G22 A): one spell. Visible, positive, '
    'no dispel type. SUPPRESS_CASTER_PROCS. Look: stock Fade 586 (SV 72, icon 331).')

dream_spent_223148 = _lockout(
    223148, 'Dream Spent', 'Shroud of the Green Flight', _ICON_NIGHTMARE_POLLEN,
    'Sunken Temple hard mode, Shroud of the Green Flight: the lockout ("Once every 2 min"), cast by the wearer on '
    'itself (triggered) from spell_sunk_item_shroud_of_the_green_flight when the shroud fades it. 120 s, a visible '
    'DUMMY marker: while it lasts the shroud cannot fire (the BFD Darkness Spent shape). AURA_IS_DEBUFF and '
    'NO_AURA_CANCEL (no right-click); no dispel type (nothing dispels it); NO_IMMUNITIES (an immune wearer still gets '
    'it). Its own lockout, not the Band\'s (G20 A). One spell for every tier (no text names its id). '
    'SUPPRESS_CASTER_PROCS. Look: stock Nightmare Pollen icon 2164.')

shroud_of_the_green_flight_223146 = _below_a_third(
    223146, 'Shroud of the Green Flight',
    'When a hit leaves you below $s1% health, you fade into the Dream, taking $223147s1% less damage for $223147d. '
    f'This cannot occur more than once every {_LOCKOUT_MS // 60000} min.',
    _ICON_FADE,
    'Sunken Temple hard mode, Shroud of the Green Flight (the Shade of Eranikus, Wake the Dreamer; cloak, Agility, '
    'Mastery), the Equip (the Gnomeregan Saved by the Bell and BFD Cloak of Dark Protection shape): a passive DUMMY '
    'aura, effect 1 amount 33 = the health threshold in percent ("below a third"; BasePoints 32 + DieSides 1). '
    + _BELOW_A_THIRD_NOTES + ' The lockout is Dream Spent 223148, the cut Fade into the Dream 223147.')
scripted_by(shroud_of_the_green_flight_223146, 'spell_sunk_item_shroud_of_the_green_flight')

# =====================================================================================================================
# Atal'alarion, The Wardens Return (hard mode)

# --- Seal of the First Chain (ring, Haste, Mastery, Equip) -----------------------------------------------------------

first_chain_223151 = spell(
    id=223151, name='First Chain', school=School.NORMAL, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=_STEP_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=_STEP_PCT - 1,
                    implicit_target_a=kit.TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_CHAINS_OF_ICE,
    notes='Sunken Temple hard mode, Seal of the First Chain: the step, cast by the wearer on itself (triggered) from '
          'spell_sunk_item_seal_of_the_first_chain after each lash. 10 s (the doc: "within 10 sec of the last"), a '
          'DUMMY amount 50 = the step in percent (BasePoints 49 + DieSides 1; G19 A: +50% a step), up to 3 stacks '
          '(CumulativeAura 3, "three steps at most"); each lash adds a stack and refreshes the 10 s (at 3 it only '
          'refreshes). spell_sunk_item_lash_of_the_first_chain reads the stacks at the lash\'s cast: 0, 1, 2, 3 stacks '
          'make the lash 100%, 150%, 200%, 250%. The same percent on every tier (G22 A); the Equip\'s text names it, '
          'so each tier carries a copy (unchanged). A visible positive buff, no dispel type. SUPPRESS_CASTER_PROCS. '
          'Look: stock Chains of Ice icon 180.',
    raw_overrides=kit.raw('Your next lash of the First Chain hits $s1% harder for each stack.',
                          'Your next lash hits $s1% harder for each stack.', spell_level=1,
                          CumulativeAura=_STEP_STACKS, AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS),
)

lash_of_the_first_chain_223150 = spell(
    id=223150, name='Lash of the First Chain', school=School.NORMAL, attributes=kit.ATTR0_NO_ACTIVE_DEFENSE,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0,
    range_yards=kit.PAYOUT_RANGE, duration_ms=_LASH_BEAM_MS,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_potency=_LASH_POTENCY, potency_kind='direct',
                    rebase_exempt=True,  # a flat amount per item level (G12 A)
                    time_basis_ms=kit.PAYOUT_MS, implicit_target_a=kit.TARGET_UNIT_TARGET_ENEMY),
             Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY,
                    implicit_target_a=kit.TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=_ICON_ARCANE_CHAINS,
    notes='Sunken Temple hard mode, Seal of the First Chain: the lash, cast by the wearer (triggered by 223149) on the '
          'enemy hit. Effect 1: Physical, base potency 70 only (rebase exempt, T 1.5 s: about 178 at level 60 on the '
          '71 tier before armor; G12 A); the tier copies scale it. Armor applies (a direct Physical hit, no bleed '
          'mechanic: Unit::IsDamageReducedByArmor). spell_sunk_item_lash_of_the_first_chain reads the wearer\'s First '
          'Chain stacks (the tier\'s 223151) before the cast and raises the hit by the step times the stacks (OnHit, '
          'before crit and mitigation: the Maraudon Shattered Bond precedent): 100%, 150%, 200%, 250% (G19 A). Effect '
          '2: a 1 s DUMMY on the enemy whose look is the chain\'s beam from the wearer (no number). DefenseType MELEE '
          '(a weapon-like hit: melee crit, Versatility), NO_ACTIVE_DEFENSE (no dodge, parry or block), ALWAYS_HIT, '
          'NO_REFLECTION, SUPPRESS_CASTER_PROCS. A direct melee class hit passes Unit::CalculateSpellDamageTaken, so '
          'it would consume the Haunted set\'s Haunting Mark: SunkenTempleHardModeItems::IsItemSpell is the skip INT '
          'adds to haunted_set_bonuses.cpp (G19, the Maraudon Khan precedent). Look: stock Evanor\'s Prison Chains '
          '45940 (SV 10270, "Chain beam, cosmetic", icon 2126); not the build\'s Spear Chain Beam 56379 (SV 12293) or '
          'Chains of Kel\'Thuzad 28410.',
    raw_overrides=kit.payout_raw('Lashes the enemy with a chain for {pot1} Physical damage.', 'Lashed by a chain.',
                                 defense=kit.DMG_CLASS_MELEE, SpellVisualID_1=_SV_PRISON_CHAINS),
)
scripted_by(lash_of_the_first_chain_223150, 'spell_sunk_item_lash_of_the_first_chain')

seal_of_the_first_chain_223149 = kit.equip_aura(
    223149, 'Seal of the First Chain', School.NORMAL, [_proc_trigger(lash_of_the_first_chain_223150.id)],
    'Your attacks and damaging spells have a chance to lash the target with a chain for '
    + pot_text(lash_of_the_first_chain_223150) + ' Physical damage. Each lash within $223151d of the last hits '
    f'$223151s1% harder, up to {_STEP_STACKS} times.',
    _ICON_ARCANE_CHAINS,
    'Sunken Temple hard mode, Seal of the First Chain (Atal\'alarion, The Wardens Return; ring, Haste, Mastery), the '
    'Equip (G19 A): a passive PROC_TRIGGER_SPELL aura that casts 223150 on the enemy hit. spell_proc: landed harmful '
    'magic and none class spells and melee and ranged swings and abilities (0x11154: Auto Shot, Shoot and Throw '
    'included; no periodic tick), damage type, hit phase (U12 A), normal or critical, 20%, 3 s internal cooldown (one '
    'lash every 6.85 s at 1.3 landed attacks a second, so the next lash lands within the 10 s step 84% of the time; '
    'every 10.5 s at 2/3 damaging casts a second). spell_sunk_item_seal_of_the_first_chain: the wearer\'s own hit '
    '(never an item\'s spell), the enemy hit alive, attackable, in combat, not under a crowd control damage breaks and '
    'never player side; one roll per cast (a Multi-Shot or a cleave rolls for its first such enemy; Blizzard\'s ticks '
    'are triggered casts and roll nothing). After the data\'s lash (AfterEffectProc) the wearer gains a stack of the '
    'tier\'s First Chain 223151, so the lash read the stacks from before it. Item auras get no Proc Chance. '
    'scale="budget": each tier above 71 carries its own Equip, proc row, lash and step. Bots: passive.',
    proc_type_mask=_ATTACKS_AND_DAMAGING_SPELLS, proc_chance=int(_SEAL_CHANCE),
)
_hit_proc(seal_of_the_first_chain_223149, _ATTACKS_AND_DAMAGING_SPELLS, _SEAL_CHANCE, _SEAL_ICD_MS)
scripted_by(seal_of_the_first_chain_223149, 'spell_sunk_item_seal_of_the_first_chain')

# --- Band of the Banished (ring, Versatility, Cooldown Haste, Equip) -------------------------------------------------

unbound_223153 = _damage_taken_cut(
    223153, 'Unbound', _UNBOUND_MS, _UNBOUND_CUT_PCT, _SV_UNSHACKLED, _ICON_UNSHACKLED, 'Unbound: damage taken '
    'reduced by $s1%.',
    'Sunken Temple hard mode, Band of the Banished: Unbound, cast by the wearer on itself (triggered) from '
    'spell_sunk_item_band_of_the_banished. 6 s, damage taken -40% in every school (MOD_DAMAGE_PERCENT_TAKEN, '
    'BasePoints -41 + DieSides 1; the HANDOFF\'s start was 30%: module docstring, Sizing). The same on every tier (G22 '
    'A): one spell. Visible, positive, no dispel type. "Unbound" is a name twin of Atal\'alarion\'s buff (nothing '
    'shared). SUPPRESS_CASTER_PROCS. Look: stock Unshackled! 55085 (SV 7278, icon 2850).')

bound_again_223154 = _lockout(
    223154, 'Bound Again', 'Band of the Banished', _ICON_CHAINS_OF_ICE,
    'Sunken Temple hard mode, Band of the Banished: the lockout ("Once every 2 min"), cast by the wearer on itself '
    '(triggered) from spell_sunk_item_band_of_the_banished when the band frees it. 120 s, a visible DUMMY marker: '
    'while it lasts the band cannot fire. Its own lockout, not the Shroud\'s (G20 A: a wearer of both gets both). '
    'AURA_IS_DEBUFF and NO_AURA_CANCEL; no dispel type; NO_IMMUNITIES. One spell for every tier (no text names its '
    'id). SUPPRESS_CASTER_PROCS. Look: stock Chains of Ice icon 180.')

band_of_the_banished_223152 = _below_a_third(
    223152, 'Band of the Banished',
    'When a hit leaves you below $s1% health, you become Unbound, taking $223153s1% less damage for $223153d. This '
    f'cannot occur more than once every {_LOCKOUT_MS // 60000} min.',
    _ICON_UNSHACKLED,
    'Sunken Temple hard mode, Band of the Banished (Atal\'alarion, The Wardens Return; ring, Versatility, Cooldown '
    'Haste), the Equip (G20 A, the Shroud\'s shape): a passive DUMMY aura, effect 1 amount 33 = the health threshold '
    'in percent (BasePoints 32 + DieSides 1). ' + _BELOW_A_THIRD_NOTES
    + ' The lockout is Bound Again 223154, the cut Unbound 223153.')
scripted_by(band_of_the_banished_223152, 'spell_sunk_item_band_of_the_banished')

# --- Jailer's Torc (neck, Haste, Cooldown Haste, Equip; healer) ------------------------------------------------------

jailers_ward_223156 = spell(
    id=223156, name="Jailer's Ward", school=School.ARCANE, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=kit.PAYOUT_RANGE, duration_ms=_WARD_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.SCHOOL_ABSORB, misc_value=_SCHOOL_MASK_ALL,
                    sp_potency=_WARD_POTENCY, potency_kind='absorb', implicit_target_a=_TARGET_UNIT_TARGET_ALLY)],
    spell_icon_id=_ICON_ARCANE_BARRIER,
    notes='Sunken Temple hard mode, Jailer\'s Torc: the ward, cast by the wearer (triggered by 223155) on the ally its '
          'helpful spell landed on. 10 s, absorbs every school, spell power potency 40 (absorb kind, G12 A: a healer '
          'item, the heal rule): about 1,450 at 1,160 spell power (1,300 from spell power, 145 from the level). An '
          'absorb gets no spell power from the engine '
          '(SCHOOL_ABSORB has no bonus case in AuraEffect::CalculateAmount), so spell_sunk_item_jailers_ward adds the '
          'generated coefficient (EffectBonusMultiplier) times the wearer\'s healing power, as Power Word: Shield does '
          '(the Razorfen Downs Rime Coat precedent). One per ally and wearer: a new proc refreshes it at full. A plain '
          'absorb: it stacks with other shields and soaks in the engine\'s absorb order. No dispel type (an enemy '
          'cannot purge it). Visible, not passive; "Jailer\'s Ward", not the build\'s Chain of the Atal\'ai (Bound). '
          'The tier copies scale it. SUPPRESS_CASTER_PROCS. Look: stock Arcane Barrier 36481 (SV 5793, icon 2294).',
    raw_overrides=kit.raw('Absorbs {pot1} damage.', 'Bound in a ward: absorbs damage.', spell_level=1,
                          SpellVisualID_1=_SV_ARCANE_BARRIER, AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS),
)
scripted_by(jailers_ward_223156, 'spell_sunk_item_jailers_ward')

jailers_torc_223155 = kit.equip_aura(
    223155, "Jailer's Torc", School.ARCANE, [_proc_trigger(jailers_ward_223156.id)],
    'Your helpful spells have a chance to bind the target in a ward that absorbs ' + pot_text(jailers_ward_223156)
    + ' damage for $223156d.',
    _ICON_ARCANE_BARRIER,
    'Sunken Temple hard mode, Jailer\'s Torc (Atal\'alarion, The Wardens Return; neck, Haste, Cooldown Haste; healer), '
    'the Equip (G8 A: "your helpful spells", Systems.md section 5; the doc says "your direct heals"): a passive '
    'PROC_TRIGGER_SPELL aura that casts 223156 on the unit the spell landed on. spell_proc: landed positive magic and '
    'none class spells (0x4400; periodic ticks are not in the flags, so a heal over time\'s ticks roll nothing), heal '
    'or no-heal type (a buff or a heal over time\'s application lands with no heal), hit phase, normal or critical, '
    '20%, 10 s internal cooldown (a ward every 17.7 s at 0.65 helpful spells a second). spell_sunk_item_jailers_torc: '
    'the wearer\'s own spell (not an item\'s), not a self-only spell (seals, forms, mounts, tracking), on the wearer '
    'or a player of its group or raid, alive, never hostile or charmed; then one roll per cast (a Chain Heal rolls for '
    'its first such ally). Item auras get no Proc Chance. scale="budget": each tier above 71 carries its own Equip, '
    'proc row and ward. Bots: passive.',
    proc_type_mask=_HELPFUL_SPELLS, proc_chance=int(_TORC_CHANCE),
)
procs_on(jailers_torc_223155, proc_flags=_HELPFUL_SPELLS, spell_type_mask=_HELPFUL_TYPES,
         spell_phase_mask=kit.PROC_SPELL_PHASE_HIT, hit_mask=kit.PROC_HIT_NORMAL_OR_CRITICAL, chance=_TORC_CHANCE,
         cooldown_ms=_TORC_ICD_MS)
scripted_by(jailers_torc_223155, 'spell_sunk_item_jailers_torc')

# --- Bloodletter's Fetish (neck, Crit, Proc Chance, Equip) -----------------------------------------------------------

bloodletting_223158 = spell(
    id=223158, name='Bloodletting', school=School.NORMAL, mechanic=_MECHANIC_BLEED, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=kit.PAYOUT_RANGE, duration_ms=_BLEED_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DAMAGE, base_potency=_BLEED_POTENCY,
                    potency_kind='periodic', rebase_exempt=True,  # a flat amount per item level (G12 A)
                    amplitude=_BLEED_TICK_MS, mechanic=_MECHANIC_BLEED,
                    implicit_target_a=kit.TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=_ICON_DEEP_WOUNDS,
    notes='Sunken Temple hard mode, Bloodletter\'s Fetish: the bleed, cast by the wearer (triggered by 223157) on the '
          'enemy it crit. Physical, base potency 50 a tick only (rebase exempt, periodic, T 2 s: about 178 a tick at '
          'level 60 on the 71 tier; G12 A), a tick every 2 s for 6 s; the tier copies scale it. No stacks, no dispel '
          'type: a new crit refreshes it (one per enemy and wearer: "it does not stack"). Mechanic BLEED 15 on the '
          'spell and the effect, so armor never reduces a tick (Unit::IsDamageReducedByArmor). DefenseType MELEE (the '
          'FX Rend\'s): its ticks never pass Unit::CalculateSpellDamageTaken, so the Haunted set\'s Haunting Mark is '
          'never consumed by it and needs no skip. ALWAYS_HIT, NO_REFLECTION, SUPPRESS_CASTER_PROCS. "Bloodletter\'s" '
          'is a name twin of RFK\'s Bloodletter\'s Throwing Knives (nothing shared). Look: stock Deep Wounds 12721 (SV '
          '121, icon 243); not the build\'s Let the Blood Flow (Rend Flesh 3147).',
    raw_overrides=kit.payout_raw('Bleeds the enemy for {pot1} Physical damage every $t1 sec for $d.',
                                 'Bleeding: {pot1} Physical damage every $t1 sec.', defense=kit.DMG_CLASS_MELEE,
                                 SpellVisualID_1=_SV_DEEP_WOUNDS),
)

bloodletters_fetish_223157 = kit.equip_aura(
    223157, "Bloodletter's Fetish", School.NORMAL, [_proc_trigger(bloodletting_223158.id)],
    'Your critical hits make the target bleed for ' + pot_text(bloodletting_223158) + ' Physical damage every '
    '$223158t1 sec for $223158d. It does not stack.',
    _ICON_DEEP_WOUNDS,
    'Sunken Temple hard mode, Bloodletter\'s Fetish (Atal\'alarion, The Wardens Return; neck, Crit, Proc Chance), the '
    'Equip (G18 A: landed critical direct hits of attacks and damaging spells): a passive PROC_TRIGGER_SPELL aura that '
    'casts 223158 on the enemy crit. spell_proc: landed harmful magic and none class spells and melee and ranged '
    'swings and abilities (0x11154; no periodic tick, so a periodic crit never counts), damage type, hit phase, '
    'critical only (HitMask 0x2), 100%, 6 s internal cooldown (the trigger rate grows with crit, Systems.md section 5; '
    'equal to the bleed, so one bleed never overlaps the next: a bleed every 9.85 s at 20% crit and 1.3 landed attacks '
    'a second). spell_sunk_item_bloodletters_fetish: the wearer\'s own hit (never an item\'s spell), a critical one, '
    'the enemy crit alive, attackable, in combat, not under a crowd control damage breaks and never player side; one '
    'check per cast (a cleave that crits on several enemies bleeds its first that passes). Item auras get no Proc '
    'Chance. scale="budget": each tier above 71 carries its own Equip, proc row and bleed.',
    proc_type_mask=_ATTACKS_AND_DAMAGING_SPELLS, proc_chance=100,
)
_hit_proc(bloodletters_fetish_223157, _ATTACKS_AND_DAMAGING_SPELLS, 100.0, _FETISH_ICD_MS, kit.PROC_HIT_CRITICAL)
scripted_by(bloodletters_fetish_223157, 'spell_sunk_item_bloodletters_fetish')
