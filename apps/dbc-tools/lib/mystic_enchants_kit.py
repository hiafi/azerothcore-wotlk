"""
Shared spell pieces of the classless enchants (`source/world/mystic_enchants*.py`):

- `enchant_aura(...)`: the hidden aura of a slotted enchant, and of a clause (`Clause.aura`);
- `self_aura(...)`: one APPLY_AURA effect on the caster;
- `healing_from_agility(...)`, `healing_from_attack_power(...)`, `ranged_ap_from_agility(...)`: stat conversions (W8);
- `taught_spell_rows(...)`: the SkillLineAbility rows that put a taught spell on its class tab;
- `strike_hit(...)`: a magic hit off a melee strike (stage W6), cast by `MysticEnchants::StrikeHit::Cast`;
- `threat_row(...)`, `threat_window(...)`: more threat, for an enchant's own damage spell or for some of the player's
  spells while a buff is on (stage W7);
- `block_hook(...)`: "each block ..." for `MysticEnchants::BlockHook` (stage W7);
- `self_heal(...)`: the combat log row of a heal by `MysticEnchants::SelfHeal` (stage W7);
- `bear_gate(...)`: "while in Bear Form or Dire Bear Form" for `MysticEnchants::BearGate` (stage W7);
- `ally_heal(...)`, `ally_hot(...)`: the combat log row of an instant heal, and the heal over time, by
  `MysticEnchants::AllyHeal`: a share of damage dealt heals the most injured allies (stage W8);
- `charges(...)`, `recharge(...)`: a spell with N charges and a recharge timer, by `MysticEnchants::Charges` (stage
  W10);
- `ally_mark(...)`: an aura on allies the caster can find again, by `MysticEnchants::AllyMarks` (stage W10);
- `cat_form(...)`, `form_gate(...)`: Cat Form with another look on its own button, and "while in" that form, by
  `MysticEnchants::FormGate` (stage W11).
"""

from __future__ import annotations

from lib import hero_abilities
from lib import mystic_enchants_types as T
from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School, SpellModOp, model
from lib.dsl.dungeon_kit import kit_raw
from lib.dsl.registry import custom_attr, procs_on, scripted_by, skill_line_ability, spell, spell_threat

TARGET_UNIT_CASTER = 1
DURATION_INFINITE = 21

ATTR0_PASSIVE = 0x00000040
ATTR0_DO_NOT_DISPLAY = 0x00000080
ATTR0_NO_AURA_CANCEL = 0x80000000
ATTR1_NO_THREAT = 0x400
ATTR2_ALLOW_DEAD_TARGET = 0x1
ATTR3_SUPPRESS_CASTER_PROCS = 0x00010000
ATTR3_SUPPRESS_TARGET_PROCS = 0x00020000
ATTR3_ALLOW_AURA_WHILE_DEAD = 0x100000
ATTR4_ALLOW_ENTERING_ARENA = 0x200000
ATTR0_CU_AURA_CANNOT_BE_SAVED = 0x01000000

ICON_PLACEHOLDER = 1

# strike_hit (stage W6 WP1): the helper's script, its range and targets, and decision 2's spell power share.
STRIKE_HIT_SCRIPT = 'spell_custom_enchant_strike_hit'
STRIKE_HIT_SP_SHARE = 0.25          # "attack power plus a quarter of that on spell power"
RANGE_ANY = 50000.0                 # cast on a unit the strike hit: a spell without a range gets almost none
TARGET_UNIT_TARGET_ENEMY = 6
ATTR3_ALWAYS_HIT = 0x00040000       # the strike already landed
DEFENSE_MAGIC = 1

# block_hook (stage W7 WP1): Holy Shield's flags (melee and ranged swings and abilities taken) and any block, partial or
# full, once per second.
BLOCK_HOOK_SCRIPT = 'spell_custom_enchant_block_hook'
PROC_FLAGS_TAKEN_BLOCKABLE = 0x8 | 0x20 | 0x80 | 0x200
PROC_HIT_BLOCK = 0x40
BLOCK_COOLDOWN_MS = 1000

# bear_gate (stage W7 WP1): the script of the enchant's aura, and the one of the two forms (form 8 both), which
# source/world/mystic_enchants.py binds.
BEAR_GATE_SCRIPT = 'spell_custom_enchant_bear_gate'
BEAR_GATE_FORM_SCRIPT = 'spell_custom_enchant_bear_gate_form'
BEAR_FORMS = (5487, 9634)

# ally_hot (stage W8 WP1): the script that lands its ticks, its target, and what keeps the cast itself inert.
ALLY_HOT_SCRIPT = 'spell_custom_enchant_ally_hot'
TARGET_UNIT_TARGET_ALLY = 21
ATTR2_IGNORE_LINE_OF_SIGHT = 0x4
ATTR2_CANT_CRIT = 0x20000000
ATTR3_IGNORE_CASTER_MODIFIERS = 0x20000000

# source/ids.yaml reservations.mystic_enchants_2 to mystic_enchants_4: the spell blocks, first and last id each. The
# two SkillLineAbility ids per spell follow one formula over all of them, counted from the first block's start.
SPELL_BLOCKS = ((226200, 227699), (227700, 228199), (228200, 228599))
SLA_BLOCK_START = 33000

# The stock class spellbook lines (write_class_advancement.SPEC_SKILL_LINES), for `taught_spell_rows`.
LINE_PRIEST_DISCIPLINE, LINE_PRIEST_HOLY, LINE_PRIEST_SHADOW = 613, 56, 78
LINE_SHAMAN_ELEMENTAL, LINE_SHAMAN_ENHANCEMENT, LINE_SHAMAN_RESTORATION = 375, 373, 374
LINE_MAGE_ARCANE, LINE_MAGE_FIRE, LINE_MAGE_FROST = 237, 8, 6
LINE_WARLOCK_AFFLICTION, LINE_WARLOCK_DEMONOLOGY, LINE_WARLOCK_DESTRUCTION = 355, 354, 593
LINE_DRUID_BALANCE, LINE_DRUID_FERAL, LINE_DRUID_RESTORATION = 574, 134, 573
PRIEST, SHAMAN, MAGE, WARLOCK, DRUID = 5, 7, 8, 9, 11


def self_aura(aura: int, amount: int, **more) -> Effect:
    """An APPLY_AURA effect on the caster. `amount` is the effect's value (base_points is the raw DBC column, one lower:
    DieSides 1). `more` goes to `Effect` (misc_value, trigger_spell, class masks, ...)."""
    return Effect(type=EffectType.APPLY_AURA, apply_aura=aura, base_points=amount - 1,
                  implicit_target_a=TARGET_UNIT_CASTER, **more)


# Stat conversions (stage W8 WP1). Each aura reads its MiscValue from the row, and 0 silently converts nothing or the
# wrong stat.
AURA_HEALING_OF_STAT_PERCENT = 175          # MiscValue: the stat
AURA_RANGED_AP_OF_STAT_PERCENT = 212        # MiscValue: the stat
AURA_HEALING_OF_ATTACK_POWER_PERCENT = 238  # MiscValue: a school mask
STAT_AGILITY = 1
ALL_SCHOOLS = 127


def healing_from_agility(pct: int) -> Effect:
    """Healing power +`pct`% of Agility."""
    return self_aura(AURA_HEALING_OF_STAT_PERCENT, pct, misc_value=STAT_AGILITY)


def healing_from_attack_power(pct: int) -> Effect:
    """Healing power +`pct`% of melee attack power."""
    return self_aura(AURA_HEALING_OF_ATTACK_POWER_PERCENT, pct, misc_value=ALL_SCHOOLS)


def ranged_ap_from_agility(pct: int) -> Effect:
    """Ranged attack power +`pct`% of Agility."""
    return self_aura(AURA_RANGED_AP_OF_STAT_PERCENT, pct, misc_value=STAT_AGILITY)


def enchant_aura(spell_id: int, name: str, text: str, *, effects: list[Effect] | None = None,
                 icon: int = ICON_PLACEHOLDER, school: School = School.SHADOW, notes: str = '', **raw):
    """The aura of a slotted enchant (`Enchant.aura`) or of a clause (`Clause.aura`): on the player while the enchant is
    on, put there by the server. Hidden (PASSIVE: never sent to the client), not cancelable, kept through death and
    entering an arena, never saved (the slots put it back at login). `effects` defaults to one DUMMY 0; the enchant's
    aura may hold a number a script reads. `text` is the tooltip the Mystic tab reads through Spell.dbc. `raw` adds or
    replaces raw Spell.dbc columns (ProcTypeMask, ...); an aura with a spell modifier or any class mask must pass its
    `SpellClassSet`, since the default 0 makes a modifier match every spell."""
    columns = dict(DurationIndex=DURATION_INFINITE, AttributesEx=ATTR1_NO_THREAT, AttributesEx2=ATTR2_ALLOW_DEAD_TARGET,
                   AttributesEx3=ATTR3_ALLOW_AURA_WHILE_DEAD, AttributesEx4=ATTR4_ALLOW_ENTERING_ARENA)
    aura = spell(
        id=spell_id, name=name, school=school, attributes=ATTR0_PASSIVE | ATTR0_NO_AURA_CANCEL,
        cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
        duration_ms=-1, effects=effects if effects is not None else [self_aura(AuraType.DUMMY, 0)], spell_icon_id=icon,
        notes=notes, raw_overrides=kit_raw(text, text, instant=True, **{**columns, **raw}),
    )
    custom_attr(aura, ATTR0_CU_AURA_CANNOT_BE_SAVED)
    return aura


def sla_row_id(spell_id: int) -> int:
    """The first of an enchant spell's two SkillLineAbility ids. ValueError for a spell outside the enchant blocks."""
    if not any(start <= spell_id <= end for start, end in SPELL_BLOCKS):
        blocks = ', '.join(f'{start}-{end}' for start, end in SPELL_BLOCKS)
        raise ValueError(f'spell {spell_id} is outside the enchant blocks {blocks}')
    return SLA_BLOCK_START + 2 * (spell_id - SPELL_BLOCKS[0][0])


def taught_spell_rows(added: T.AddedSpell, stock_line: int) -> None:
    """Puts a taught spell on its class tab: one SkillLineAbility row on the class's stock spec line (`stock_line`, a
    LINE_* above) for the class itself, one on the class's Hero line for a Hero, as `source/world/hero_abilities.py`
    does. AcquireMethod 0: holding the line never teaches the spell. The ids follow from the spell id."""
    if not added.taught:
        raise ValueError(f'spell {added.spell} is not a taught spell')
    row_id = sla_row_id(added.spell)
    rows = ((stock_line, 1 << (added.class_id - 1)),
            (hero_abilities.skill_line_id(added.class_id), hero_abilities.HERO_CLASS_MASK))
    for offset, (line, class_mask) in enumerate(rows):
        skill_line_ability(id=row_id + offset, skill_line=line, spell_id=added.spell, class_mask=class_mask,
                           race_mask=0, min_skill_line_rank=1, acquire_method=0)


def strike_hit(spell_id: int, name: str, school: School, ap_potency: float, *, spell_level: int, text: str,
               sp_share: float = STRIKE_HIT_SP_SHARE, icon: int = ICON_PLACEHOLDER, notes: str = '', **raw):
    """A magic hit off a melee strike (stage W6 WP1, census-w6/WP1-REPORT.md "Shared pieces"; Master of Shadows' Shadow
    Strike 227031 is the model). Cast only by `MysticEnchants::StrikeHit::Cast` (C++), which passes the strike's crit and
    a percent multiplier; the script `spell_custom_enchant_strike_hit` is bound here and applies both.

    Family 0 and no class mask (no strike or class talent reads it, no strike proc row sees it), MAGIC, ALWAYS_HIT,
    SUPPRESS_CASTER_PROCS, a real range, instant, no GCD. Potency: `ap_potency` on attack power (melee attack power for
    a non-ranged spell) and `sp_share` of it on spell power (decision 2: a quarter; 0 for attack power only).
    `spell_level` is the potency anchor (the strike's own level). Effect 1 is the hit; effects 2 and 3 are the two
    DUMMY carriers the script reads (the multiplier in percent, the crit flag). `text` is the tooltip, e.g.
    'Deals {pot1} Holy damage.'. `raw` adds or replaces raw Spell.dbc columns (SpellVisualID_1, ...)."""
    carrier = dict(type=EffectType.DUMMY, base_points=0, die_sides=0, implicit_target_a=TARGET_UNIT_TARGET_ENEMY)
    helper = spell(
        id=spell_id, name=name, school=school, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
        mana_cost_pct=0, range_yards=RANGE_ANY,
        effects=[
            Effect(type=EffectType.SCHOOL_DAMAGE, ap_potency=ap_potency, sp_potency=ap_potency * sp_share,
                   potency_kind='direct', implicit_target_a=TARGET_UNIT_TARGET_ENEMY),
            Effect(**carrier),   # the multiplier, a percent (0, not passed: 100)
            Effect(**carrier),   # 1 when the strike crit
        ],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(text, instant=True, **{
            'AttributesEx3': ATTR3_ALWAYS_HIT | ATTR3_SUPPRESS_CASTER_PROCS, 'DefenseType': DEFENSE_MAGIC,
            'ProcChance': 101, 'SpellLevel': spell_level, **raw}),
    )
    scripted_by(helper, STRIKE_HIT_SCRIPT)
    return helper


def threat_row(damage, pct_mod: float) -> dict:
    """Multiplies the threat of `damage`, a damage spell the enchant declares, by `pct_mod` (one `spell_threat` row;
    2.0: twice its damage). It multiplies with a `threat_window` and with the player's stance or form. The row's flat
    threat is 0: with a row, the engine's own small flat threat (the spell's level) is gone.

    Only a spell declared in the enchant blocks: a row on a stock spell would change it for every player. ValueError
    for a spell that can make no threat at all."""
    if not isinstance(damage, model.Spell):
        raise ValueError(f'threat_row({damage!r}): pass the declared spell, never a stock id')
    sla_row_id(damage.id)   # raises outside the enchant blocks
    raw = damage.raw_overrides or {}
    if raw.get('AttributesEx', 0) & ATTR1_NO_THREAT or raw.get('AttributesEx3', 0) & ATTR3_SUPPRESS_TARGET_PROCS:
        raise ValueError(f'threat_row({damage.id}): the spell makes no threat (AttributesEx 0x400), or none on a '
                         'target not yet in combat (AttributesEx3 0x20000)')
    return spell_threat(damage, flat_mod=0, pct_mod=pct_mod)


def threat_window(spell_id: int, name: str, pct: int, *, family: int, masks: tuple[int, int, int], duration_ms: int,
                  text: str, aura_text: str | None = None, icon: int = ICON_PLACEHOLDER,
                  school: School = School.NORMAL, notes: str = '', **raw):
    """A visible self buff: +`pct`% threat from the player's spells of `family` with any of the `masks` bits (the three
    SpellClassMask dwords), for `duration_ms`. Cast it triggered from the enchant's script. Two of them on one spell
    add up; the result multiplies with a `spell_threat` row and the stance or form.

    The threat is read when the damage lands, so a bolt in the air counts if it lands inside the window. For "your next
    X" no ProcCharges (ValueError): a cast that hits nothing would keep the charge and a missile would lose it at
    launch. Read the buff in the SpellScript's BeforeCast and remove it in AfterCast, which for an instant spell without
    a missile runs after every target was hit. Never saved."""
    if not family or not any(masks):
        raise ValueError(f'threat_window({spell_id}): needs a spell family and a mask, or it matches the wrong spells')
    if raw.get('ProcCharges'):
        raise ValueError(f'threat_window({spell_id}): no ProcCharges, remove the buff in AfterCast')
    columns = dict(AttributesEx=ATTR1_NO_THREAT, AttributesEx3=ATTR3_SUPPRESS_CASTER_PROCS, SpellClassSet=family,
                   **{f'EffectSpellClassMaskA_{n}': mask for n, mask in enumerate(masks, start=1) if mask})
    window = spell(
        id=spell_id, name=name, school=school, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
        mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=duration_ms,
        effects=[self_aura(AuraType.ADD_PCT_MODIFIER, pct, misc_value=int(SpellModOp.THREAT))], spell_icon_id=icon,
        notes=notes, raw_overrides=kit_raw(text, text if aura_text is None else aura_text, instant=True,
                                           **{**columns, **raw}),
    )
    custom_attr(window, ATTR0_CU_AURA_CANNOT_BE_SAVED)
    return window


def block_hook(aura) -> None:
    """Lets `aura` (an `enchant_aura` of the enchant or of a clause) answer the player's blocks, at most once per
    second: its `spell_proc` row and script. The C++ side registers a `MysticEnchants::BlockHook::Listener` for the
    aura's id, which checks its own clause. An aura has one `spell_proc` row, so an enchant whose aura procs on
    something else gives the block a clause aura (`Clause.aura`)."""
    procs_on(aura, proc_flags=PROC_FLAGS_TAKEN_BLOCKABLE, hit_mask=PROC_HIT_BLOCK, chance=100,
             cooldown_ms=BLOCK_COOLDOWN_MS)     # no phase mask: the loader refuses one on taken flags
    scripted_by(aura, BLOCK_HOOK_SCRIPT)


def self_heal(spell_id: int, name: str, text: str, *, school: School = School.HOLY, icon: int = ICON_PLACEHOLDER,
              notes: str = ''):
    """The name, icon and school a heal of the player itself has in the combat log. Never cast: the enchant's script
    heals through `MysticEnchants::SelfHeal` (C++), with a share of damage dealt or of maximum health, so the effect is
    an empty DUMMY with no potency. Class set 0 and DefenseType 0: no class modifier, no spell power, no critical
    strike. It takes no raw columns, so it cannot get NO_THREAT: the heal makes threat like any other."""
    return spell(
        id=spell_id, name=name, school=school, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
        mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=0,
        effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_CASTER)], spell_icon_id=icon,
        notes=notes, raw_overrides=kit_raw(text, instant=True),
    )


def ally_heal(spell_id: int, name: str, text: str, *, school: School = School.HOLY, icon: int = ICON_PLACEHOLDER,
              notes: str = ''):
    """The name, icon and school a heal of allies has in the combat log, one per enchant. Never cast: the enchant's
    script heals through `MysticEnchants::AllyHeal::HealFromDamage` or `Heal` (C++). The same inert row as `self_heal`:
    no class set, no potency, no critical strike, and threat like any heal."""
    return self_heal(spell_id, name, text, school=school, icon=icon, notes=notes)


def ally_hot(spell_id: int, name: str, text: str, *, duration_ms: int, tick_ms: int = 1000,
             aura_text: str | None = None, school: School = School.HOLY, icon: int = ICON_PLACEHOLDER,
             visual: int = 0, notes: str = ''):
    """A heal over time of a share of damage dealt, a visible buff on the ally. Cast only by
    `MysticEnchants::AllyHeal::HealOverTime` (C++), which passes the amount of a tick; its `HotMode` says whether a new
    one adds what the running one still owes or replaces it. `duration_ms` is a whole number of `tick_ms`.

    The ticks are a PERIODIC_DUMMY that the script lands as the instant heal lands: haste, critical strikes and the
    caster's healing modifiers do not touch them and they raise no proc event, so the total is exactly the share. The
    row has no potency: the damage already carries it. Class set 0, no line of sight, never saved."""
    if duration_ms <= 0 or tick_ms <= 0 or duration_ms % tick_ms:
        raise ValueError(f'ally_hot({spell_id}): {duration_ms} ms is not a whole number of {tick_ms} ms ticks')
    columns = {'AttributesEx2': ATTR2_IGNORE_LINE_OF_SIGHT | ATTR2_CANT_CRIT,
               'AttributesEx3': ATTR3_SUPPRESS_CASTER_PROCS | ATTR3_IGNORE_CASTER_MODIFIERS}
    if visual:
        columns['SpellVisualID_1'] = visual
    hot = spell(
        id=spell_id, name=name, school=school, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
        mana_cost_pct=0, range_yards=RANGE_ANY, duration_ms=duration_ms,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DUMMY, amplitude=tick_ms,
                        implicit_target_a=TARGET_UNIT_TARGET_ALLY)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(text, text if aura_text is None else aura_text, instant=True, **columns),
    )
    custom_attr(hot, ATTR0_CU_AURA_CANNOT_BE_SAVED)
    scripted_by(hot, ALLY_HOT_SCRIPT)
    return hot


def bear_gate(aura) -> None:
    """Opens and closes `aura`'s bear gate when the enchant is slotted or unslotted inside the form. `aura` is the aura
    of the slotted enchant. The C++ side registers a `MysticEnchants::BearGate::Listener` for its id, whose `formAura`
    is another `enchant_aura` of the enchant: on the player only in Bear Form or Dire Bear Form. Never a Stances mask on
    an enchant aura: the next form change would take it off for good."""
    scripted_by(aura, BEAR_GATE_SCRIPT)


# Spell charges with a recharge timer (stage W10 WP1), the rows of `EnchantCharges.h`.
RECHARGE_SCRIPT = 'spell_custom_enchant_recharge'


def _charge_buff(spell_id: int, name: str, text: str, effect: Effect, duration_ms: int, school: School, icon: int,
                 notes: str, **raw):
    """What both rows are: a visible buff on the player that it cannot cancel, that no dispel or arena takes, that
    stays through death and that is never saved (the enchant aura gives full charges again at login)."""
    buff = spell(
        id=spell_id, name=name, school=school, attributes=ATTR0_NO_AURA_CANCEL, cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=duration_ms,
        effects=[effect], spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(text, text, instant=True, AttributesEx=ATTR1_NO_THREAT,
                              AttributesEx2=ATTR2_ALLOW_DEAD_TARGET,
                              AttributesEx3=ATTR3_ALLOW_AURA_WHILE_DEAD | ATTR3_SUPPRESS_CASTER_PROCS,
                              AttributesEx4=ATTR4_ALLOW_ENTERING_ARENA, **raw),
    )
    custom_attr(buff, ATTR0_CU_AURA_CANNOT_BE_SAVED)
    return buff


def charges(spell_id: int, name: str, text: str, *, maximum: int, school: School = School.ARCANE,
            icon: int = ICON_PLACEHOLDER, notes: str = ''):
    """The charges of a spell, one stack each, `maximum` at most, until spent. The spell takes
    `CasterAuraSpell=spell_id`, so the client grays it without a charge, and its script spends one in OnCast
    (`MysticEnchants::Charges::Spend`)."""
    if maximum < 2:
        raise ValueError(f'charges({spell_id}): {maximum} charges are a plain cooldown')
    return _charge_buff(spell_id, name, text, self_aura(AuraType.DUMMY, 0), -1, school, icon, notes,
                        DurationIndex=DURATION_INFINITE, CumulativeAura=maximum)


def recharge(spell_id: int, name: str, text: str, *, charges_spell: int, duration_ms: int,
             school: School = School.ARCANE, icon: int = ICON_PLACEHOLDER, notes: str = ''):
    """The recharge timer of `charges_spell` (its row is `charges`): each time it runs out, one charge comes back and it
    starts again until all are there. No haste shortens it. The C++ functions take this row's id."""
    timer = _charge_buff(spell_id, name, text, self_aura(AuraType.DUMMY, 0, misc_value=charges_spell), duration_ms,
                         school, icon, notes)
    scripted_by(timer, RECHARGE_SCRIPT)
    return timer


ALLY_MARK_SCRIPT = 'spell_custom_enchant_ally_mark'


def ally_mark(aura) -> None:
    """Makes `aura` (an aura spell cast on allies, on its first effect) a mark: the caster keeps a list of the allies
    that have it, for "each ally with your X" and for "X does not run down while you channel"
    (`MysticEnchants::AllyMarks`). The aura may bind a script of its own as well."""
    scripted_by(aura, ALLY_MARK_SCRIPT)


# A cat form of an enchant (stage W11 WP1): Cat Form 768's row with a forced look (`EnchantFormGate.h`).
FORM_SCRIPT = 'spell_custom_enchant_form'               # the cast, refused while the clause is not usable
FORM_AURA_SCRIPT = 'spell_custom_enchant_form_aura'     # the form went on or off
FORM_GATE_SCRIPT = 'spell_custom_enchant_form_gate'     # the enchant went on or off
NPC_SERPENT_LOOK, NPC_WORGEN_LOOK = 300391, 300392      # source/world/mystic_enchants_shared.py: only their display
FORM_CAT = 1
MECHANIC_POLYMORPH = 17
FAMILY_DRUID = 7
ATTR0_NO_IMMUNITIES = 0x20000000    # on a transform: the look is forced, it wins over the form's own model
CAT_FORM_ATTR0 = 0x50010            # with 0x10000, not while shapeshifted: the client leaves another form first
CAT_FORM_COST_PCT = 35


def cat_form(spell_id: int, name: str, look: int, *, text: str, aura_text: str, icon: int, notes: str = ''):
    """A form spell that is Cat Form in all but its look and its button: form 1, Cat Form's cost, GCD, family bit
    (cheaper and faster shifting reads it) and exclusions. `look` is a creature entry; its display is an effect of the
    form itself (Cat Form's third effect does nothing), so it goes with the form and wins over the player's own choice
    of a cat, which plain Cat Form keeps. The display's own scale counts, the creature row's does not.

    Taught with `original=768` and put on LINE_DRUID_FERAL by the caller. Never NO_AURA_CANCEL or PASSIVE: the player
    could not leave the form. The aura is saved like Cat Form. The C++ side registers a
    `MysticEnchants::FormGate::Listener` with this `formSpell`; without one the form cannot be cast."""
    form = spell(
        id=spell_id, name=name, school=School.NORMAL, attributes=CAT_FORM_ATTR0 | ATTR0_NO_IMMUNITIES, cast_time_ms=0,
        cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=CAT_FORM_COST_PCT, range_yards=RANGE_SELF,
        duration_ms=-1, effects=[
            self_aura(AuraType.MOD_SHAPESHIFT, 0, misc_value=FORM_CAT),
            self_aura(AuraType.MECHANIC_IMMUNITY, 0, misc_value=MECHANIC_POLYMORPH),
            self_aura(AuraType.TRANSFORM, 0, misc_value=look),
        ], spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(
            text, aura_text, instant=True, AttributesEx=0x18000, AttributesEx4=0x200000, ShapeshiftExclude=0x40000002,
            BaseLevel=20, SpellLevel=20, ProcChance=101, DurationIndex=DURATION_INFINITE, SpellVisualID_1=4228,
            ActiveIconID=122, NameSubtext_Lang_enUS='Shapeshift', StartRecoveryCategory=133, StartRecoveryTime=1500,
            SpellClassSet=FAMILY_DRUID, SpellClassMask_1=0x80000000, StanceBarOrder=2),
    )
    scripted_by(form, FORM_SCRIPT)
    scripted_by(form, FORM_AURA_SCRIPT)
    return form


def form_gate(aura) -> None:
    """Opens and closes the form gate when the enchant is slotted or unslotted inside its form. `aura` is the aura of the
    slotted enchant (`Listener.enchantAura`). What must be on only in the form is the listener's `formAura`."""
    scripted_by(aura, FORM_GATE_SCRIPT)
