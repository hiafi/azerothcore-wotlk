"""
Dataclasses for the DSL's hand-authored spell/talent/tab/skill-line-ability
declarations - see this package's `__init__.py` docstring.

Each `to_entry()` produces exactly the dict shape `lib/source.py`'s
`load_spells_csv`/`load_talents_yaml` already produce (same keys
`lib/build.py`'s `build_spell_row`/`build_talent_row`/`build_talenttab_row`/
`build_skilllineability_row` already read) - that's what lets Phase 0 prove
fidelity by feeding both an old CSV-parsed entry and a new DSL-built entry
through the *same*, completely unmodified `build.py` and asserting the two
full-width rows come out identical (`lib/test_dsl.py`), and what will let
Phase 1 wire `source/classes/*.py` into `generate.py` as a second input
without changing `build.py`/`resolve.py`/`dbcfmt.py`/`lint.py`/`sql_out.py`/
`patch_out.py` at all.
"""

from __future__ import annotations

import dataclasses
from dataclasses import dataclass, field

from .. import potency as _potency

# A weapon strike's flat part declared on its own weapon-damage effect, beside a WEAPON_PERCENT_DAMAGE effect: exempt
# from the potency rebase like a weapon_potency flat (level60-stat-curve HANDOFF 1.7 / 1.9, LS5b ruling 1).
_WEAPON_DAMAGE_EFFECT_TYPES = frozenset((17, 58, 121))  # WEAPON_DAMAGE_NOSCHOOL, WEAPON_DAMAGE, NORMALIZED_WEAPON_DMG


def _int(value) -> int | None:
    """`None` stays `None` (build.py's `entry.get(field, 0) or 0` already
    treats that the same as 0); anything else - a plain int or one of
    constants.py's IntEnum/IntFlag members - collapses to a plain int, since
    that's the type build_spell_row/etc. and json.dumps (raw_overrides,
    effectN) both expect."""
    return None if value is None else int(value)


SPELLFAMILY_HUNTER = 9
SPELL_DAMAGE_CLASS_MELEE = 2
SPELL_DAMAGE_CLASS_RANGED = 3
SPELL_ATTR0_USES_RANGED_SLOT = 0x2
PET_FAMILY_BIT = 0x10000000  # SpellClassMask_2 (d1) b28: every pet-cast hunter-family spell carries it
ITEM_SUBCLASS_MASK_WEAPON_RANGED = (1 << 2) | (1 << 3) | (1 << 18) | (1 << 16)  # bow, gun, crossbow, thrown


def uses_ranged_attack_power(attributes: int, raw_overrides: dict) -> bool:
    """True when the server adds ranged attack power, not melee, to this spell's AP coefficient:
    `SpellInfo::IsRangedWeaponSpell()` (a Hunter-family spell, a ranged-weapon requirement, or
    SPELL_ATTR0_USES_RANGED_SLOT) and not a melee damage class (Unit::SpellDamageBonusDone /
    SpellHealingBonusDone). A spell row is built from its declaration alone, so every field read
    here is in `raw_overrides` or it's 0."""
    family_flags_2 = raw_overrides.get("SpellClassMask_2", 0) or 0
    ranged = (
        (raw_overrides.get("SpellClassSet", 0) == SPELLFAMILY_HUNTER and not family_flags_2 & 0x10000000)
        or (raw_overrides.get("EquippedItemSubclass", 0) or 0) & ITEM_SUBCLASS_MASK_WEAPON_RANGED
        or (attributes or 0) & SPELL_ATTR0_USES_RANGED_SLOT
    )
    return bool(ranged) and raw_overrides.get("DefenseType", 0) != SPELL_DAMAGE_CLASS_MELEE


@dataclass
class Effect:
    """One `effectN` slot. Field names/defaults mirror the JSON schema
    documented in apps/dbc-tools/README.md's "Source files" section exactly
    - `type` is required (an all-zero/absent effect is modeled by leaving
    the slot out of `Spell.effects` entirely, not by an all-default
    `Effect()`), everything else defaults the same way a blank CSV JSON
    field already does."""

    type: int
    base_points: int = 0
    points_per_level: float = 0.0
    die_sides: int = 1
    mechanic: int = 0
    implicit_target_a: int = 0
    implicit_target_b: int = 0
    apply_aura: int = 0
    amplitude: int = 0
    misc_value: int = 0
    trigger_spell: int = 0
    chain_targets: int = 0
    radius_yards: float | None = None
    # Potency system (docs/potency-system.md, PLAN P2) - when either is nonzero (or
    # weapon_potency is set), base_points/points_per_level/die_sides below are *generated* by
    # Spell.to_entry() from these, not hand-authored - see that method's potency pass.
    # ap_potency can't combine with weapon_potency on one effect ("Weapon attacks": "the flat part
    # carries no attack power coefficient... a designer who wants more scaling raises the weapon
    # percent instead"). sp_potency CAN combine with weapon_potency, but only as a small flat bonus
    # (lib.potency.WEAPON_FLAT_BONUS_MAX or less, "kept low (10 or less)") riding on the same hit -
    # "Decided, implementation: one hit through the weapon effect".
    sp_potency: float = 0.0
    ap_potency: float = 0.0
    potency_kind: str | None = None  # one of lib.potency.VALID_KINDS; default KIND_DIRECT
    weapon_potency: float | None = None
    time_basis_ms: int | None = None  # "Time basis" override, e.g. an off-GCD proc payout
    # Drives the base-damage line in place of sp_potency + ap_potency, for the rare effect whose
    # base shouldn't equal what its SP/AP coefficients alone would imply - see lib.potency.resolve.
    # Never changes sp_coefficient/ap_coefficient, only EffectBasePoints/RealPointsPerLevel/the
    # correction row.
    base_potency: float | None = None
    # Set instead of sp_potency/ap_potency/weapon_potency on a damage/heal/absorb effect whose real
    # value is computed entirely by its own SpellScript at runtime, bypassing CalcValue - a
    # percent-of-other-damage effect (docs/potency-system.md's "Out of scope by design": "Ignite,
    # Deep Wounds"), e.g. Conflagrate reading Immolate/Shadowflame's live DoT total via
    # ComputeFullDurationTotal and pushing it through SetSpellValue. The DBC EffectBasePoints/
    # EffectBonusMultiplier fields on an effect like this are dead (tooltip text only), so
    # potency_report.py would otherwise print a meaningless implied-potency number for it forever -
    # this is the human's one-line declaration that it's deliberately out of scope, not an
    # unreviewed row, and why (freeform reason string, required - shows up nowhere else).
    potency_excluded: str | None = None
    # Finishers (docs/potency-system.md's "Combo points don't scale with level" / PLAN P6 step 4) -
    # a per-combo-point potency, resolved the same way as sp_potency/ap_potency (same C(L), same
    # time basis as this effect's own sp_potency/ap_potency) but landing in the
    # spell_potency_correction row's cp_line/cp_correction_per_level/cp_ap columns instead of
    # EffectBasePoints/spell_bonus_data - the DBC's own EffectPointsPerCombo_N has no per-level
    # field, so it's always zeroed (forced to 0 in raw_overrides) once either is set, and
    # SpellPotency::Apply() adds `comboPoints * (the per-combo-point line, with its own low-level
    # correction, plus cp_ap * attack power)` on top of the flat sp_potency/ap_potency above. Never
    # combines with weapon_potency - no finisher is a weapon strike.
    cp_sp_potency: float = 0.0
    cp_ap_potency: float = 0.0
    # PLAN P6 step 5 (Feral pass, Ferocious Bite): mirrors base_potency, but for the per-combo-point
    # line instead of the flat one - overrides what feeds cp_line (spell_potency_correction) without
    # touching cp_ap (still derived straight from cp_ap_potency). Needed when a finisher's stock
    # per-combo flat/AP split doesn't sit at the ratio one cp_ap_potency value alone implies
    # (cp_line/cp_ap is always C60/((1/100)*(t/3.5)/r) for a bare cp_ap_potency - a fixed ratio,
    # since both come from the same number - so a stock split at a different ratio, like Ferocious
    # Bite's 36 flat vs 0.07 AP per combo point, needs this second lever, the same way base_potency
    # exists for the flat line). See docs/potency-system.md's "Attack power abilities" worked
    # derivation for Ferocious Bite's own numbers.
    cp_base_potency: float | None = None
    # Item effect copies (lib/item_spell_copies.py, `scale="budget"`): a percent aura amount (damage done or taken %,
    # ...) normally stays the same on every tier; True scales this effect's amount by the tier's ratio like a stat
    # aura's (Scarlet gear review m5, 2026-11-20: the Rallying Standard's damage and Treads of Denial's damage
    # taken). Only read by the copy builder; never written to a row.
    scale_amount: bool = False
    # Item effect copies: {tier name: potency}, a floor on this effect's one scaled potency field in that tier's copy,
    # so a low tier never reads below a designer number: the copy takes max(declared x ratio, floor) (Blackfathom
    # Deeps gear M2 B, user 2026-12-11: the Normal tier at the stock procs' values). The reference tier keeps the
    # declared value. Only read by the copy builder; never written to a row. None (every other effect) changes
    # nothing.
    copy_floor: dict | None = None
    # Potency rebase (level60-stat-curve HANDOFF 1.9, LS5b ruling 4): True resolves this effect at a = b = 1 and the
    # stock heal coefficient multiplier (lib.potency.PotencyEffect.rebase_exempt): the item absorbs that scale with
    # item level (the hunter pet abilities were ruled onto attack power potency). A strike's flat part on its own
    # weapon-damage effect (WEAPON_DAMAGE_NOSCHOOL 17, WEAPON_DAMAGE 58, NORMALIZED_WEAPON_DMG 121) is exempt without
    # it (ruling 1).
    rebase_exempt: bool = False

    @property
    def has_potency(self) -> bool:
        return bool(
            self.sp_potency or self.ap_potency or self.weapon_potency is not None
            or self.base_potency is not None or self.cp_sp_potency or self.cp_ap_potency
            or self.cp_base_potency is not None
        )

    @property
    def has_cp_potency(self) -> bool:
        return bool(self.cp_sp_potency or self.cp_ap_potency or self.cp_base_potency is not None)

    def to_dict(self) -> dict:
        if self.potency_excluded and self.has_potency:
            raise ValueError(
                "potency_excluded can't be combined with sp_potency/ap_potency/weapon_potency on "
                "the same effect - an effect either has a potency or is declared out of scope, not "
                "both"
            )
        d = {
            "type": _int(self.type),
            "base_points": self.base_points,
            "points_per_level": self.points_per_level,
            "die_sides": self.die_sides,
            "mechanic": _int(self.mechanic),
            "implicit_target_a": self.implicit_target_a,
            "implicit_target_b": self.implicit_target_b,
            "apply_aura": _int(self.apply_aura),
            "amplitude": self.amplitude,
            "misc_value": self.misc_value,
            "trigger_spell": self.trigger_spell,
            "chain_targets": self.chain_targets,
        }
        # `radius_yards` is deliberately OMITTED (not set to None) when unset - lib/build.py's
        # build_spell_row does `effect.get("radius_yards", default_radius)`, which only falls
        # back to the spell-level radius when the key is *absent*, not when it's present-but-
        # None (that means "explicitly no radius", a real distinct case). Found via Phase 4's
        # real-data verification (spell 200008, Frozen Orb Pulse) - shipping this as
        # `"radius_yards": self.radius_yards` unconditionally silently broke radius inheritance
        # for every effect that relies on it, dropping EffectRadiusIndex to 0. See
        # `apps/dbc-tools/lib/test_dsl.py`'s regression test for this exact case.
        if self.radius_yards is not None:
            d["radius_yards"] = self.radius_yards
        if self.potency_excluded:
            d["_potency_excluded"] = self.potency_excluded
        return d


def ApplyAura(aura: int, base_points: int = 0, **kwargs) -> Effect:
    """Sugar for the overwhelmingly common `type=EffectType.APPLY_AURA`
    case - `ApplyAura(AuraType.MOD_DECREASE_SPEED, base_points=-17, ...)`
    instead of spelling out `type=EffectType.APPLY_AURA, apply_aura=...`
    every time. Any other `Effect` field (amplitude, implicit_target_a,
    duration-affecting radius_yards, ...) still passes through as a kwarg."""
    from .constants import EffectType

    return Effect(type=EffectType.APPLY_AURA, apply_aura=aura, base_points=base_points, **kwargs)


def Damage(base_points: int, points_per_level: float = 0.0, **kwargs) -> Effect:
    """Sugar for `type=EffectType.SCHOOL_DAMAGE`."""
    from .constants import EffectType

    return Effect(
        type=EffectType.SCHOOL_DAMAGE,
        base_points=base_points,
        points_per_level=points_per_level,
        **kwargs,
    )


@dataclass
class Spell:
    """One `Spell.dbc` row. Field names mirror `SPELL_CSV_FIELDNAMES` in
    `lib/source.py` (minus `_source_file`, which is CSV-file bookkeeping
    with no DSL equivalent) exactly, so `to_entry()`'s output needs zero
    translation in `build_spell_row`.

    `effects` replaces the CSV's positional `effect1`/`effect2`/`effect3`
    columns with an ordered list (at most 3) - index 0 is Effect_1, etc.
    An element can be `None` for a genuinely-empty slot that precedes a
    populated one (e.g. Effect_1 empty, Effect_2 real) - don't compact those
    away; `EffectSpellClassMask{A,B,C}_{1,2,3}`'s letter=effect-index
    convention (see `apps/dbc-tools/README.md`'s gotcha) means which literal
    slot an effect lands in can matter to a *different* spell's classmask
    override. `raw_overrides` is unchanged: the exact same any-column-name
    escape hatch, applied last, that already makes `pull.py` lossless."""

    id: int
    name: str
    school: int = 0
    dispel: int = 0
    mechanic: int = 0
    attributes: int = 0
    category: int = 0
    cast_time_ms: int | None = None
    cooldown_ms: int | None = None
    category_cooldown_ms: int | None = None
    power_type: int = 0
    mana_cost: int | None = None
    mana_cost_pct: int | None = None
    # or constants.RANGE_SELF; a pair is (enemy, ally) maxima - see ReuseContext.range_index
    range_yards: float | str | tuple[float, float] | None = None
    radius_yards: float | None = None
    duration_ms: int | None = None
    effects: list[Effect | None] = field(default_factory=list)
    spell_icon_id: int | None = None
    spell_weight: float | None = None
    coeff_weight: float | None = None
    raw_overrides: dict | None = None
    notes: str | None = None
    # P9: a `tooltip_vars(...)` result (lib/dsl/tooltip.py's TooltipVars); sets SpellDescriptionVariableID.
    tooltip_vars: object | None = None
    # (rap_pct, sp_pct) - pet ability tooltips (hunter-rework SHARED C7.11, PET.md 4.3a): the spell is cast
    # by a hunter pet whose attack power is `rap_pct`% of the owner's ranged attack power plus `sp_pct`% of
    # the owner's spell power, so each effect's tooltip stat term becomes `c*rap_pct/100*$RAP+c*sp_pct/100*$SP`
    # (`c` = that effect's ap_coefficient) instead of `c*$AP`, which the client fills from the hunter's
    # *melee* attack power. Only for a pet-bit spell (SpellClassMask_2 d1 b28) with no sp_potency; None keeps
    # today's output byte for byte.
    pet_owner_scaling: tuple[float, float] | None = None
    # Rogue T1 (PLAN s1D.12): the SpellDuration row's MaxDuration when it differs from `duration_ms` (the row's
    # Duration, the minimum). The core scales an aura's duration by the caster's combo points between the two
    # (`WorldObject::CalcSpellDuration`: `min + (max - min) * comboPoints / 5`), so Rupture's 4 s + 4 s per combo point
    # is `duration_ms=4000, max_duration_ms=24000`. The client's `$d` shows the minimum only, and the periodic tick
    # count behind a `.total` potency tooltip also reads `duration_ms`: a spell with a range owns its per-tick and
    # total numbers (RG0 / the spec stage). Unset leaves the entry byte for byte what it was.
    # The core scales by whatever combo points the CASTER HOLDS when the aura is created, finisher or not
    # (CalcSpellDuration does not check SpellInfo::NeedsComboPoints, and the points are only cleared in the finish
    # phase, Spell.cpp:4414): so put the range on the spell that creates the aura inside the finisher's own cast. A
    # non-finisher with a range scales by the points it happens to find (and spends none); a helper triggered after the
    # finisher consumed its points (an AfterHit script cast, a stored-bleed tick spell) always gets the minimum.
    max_duration_ms: int | None = None

    def __post_init__(self) -> None:
        # Populated by _resolve_potency() during to_entry() - lib.dsl.registry.spell() reads
        # these to auto-emit the spell_bonus_data/spell_potency_correction rows a potency effect
        # needs, the same way to_entry() itself only ever returns the plain Spell.dbc dict shape
        # (see this class's own docstring on why that shape can't grow new keys for them).
        self.potency_bonus_row: dict | None = None
        self.potency_correction_rows: list[dict] = []

    def to_entry(self) -> dict:
        if len(self.effects) > 3:
            raise ValueError(
                f"spell {self.id} ({self.name}): a spell has at most 3 effects, got "
                f"{len(self.effects)}"
            )
        raw_overrides = dict(self.raw_overrides) if self.raw_overrides else {}
        if self.tooltip_vars is not None:
            if "SpellDescriptionVariableID" in raw_overrides:
                raise ValueError(
                    f"spell {self.id} ({self.name}): set either tooltip_vars= or raw_overrides' "
                    f"SpellDescriptionVariableID, not both"
                )
            raw_overrides["SpellDescriptionVariableID"] = self.tooltip_vars.id
        if self.pet_owner_scaling is not None:
            self._check_pet_owner_scaling(raw_overrides)
        if self.max_duration_ms is not None:
            self._check_max_duration(raw_overrides)
        effect_dicts = [(e.to_dict() if e is not None else None) for e in self.effects]
        effect_dicts += [None, None, None]
        if any(e is not None and e.has_potency for e in self.effects):
            self._resolve_potency(effect_dicts, raw_overrides)
        entry = {
            "id": self.id,
            "name": self.name,
            "school": _int(self.school),
            "dispel": _int(self.dispel),
            "mechanic": _int(self.mechanic),
            "attributes": _int(self.attributes),
            "category": _int(self.category),
            "cast_time_ms": self.cast_time_ms,
            "cooldown_ms": self.cooldown_ms,
            "category_cooldown_ms": self.category_cooldown_ms,
            "power_type": _int(self.power_type),
            "mana_cost": self.mana_cost,
            "mana_cost_pct": self.mana_cost_pct,
            "range_yards": self.range_yards,
            "radius_yards": self.radius_yards,
            "duration_ms": self.duration_ms,
            "effect1": effect_dicts[0],
            "effect2": effect_dicts[1],
            "effect3": effect_dicts[2],
            "spell_icon_id": self.spell_icon_id,
            "spell_weight": self.spell_weight,
            "coeff_weight": self.coeff_weight,
            "raw_overrides": raw_overrides or None,
            "notes": self.notes,
        }
        if self.max_duration_ms is not None:
            entry["max_duration_ms"] = self.max_duration_ms  # only when set: no new key on any other spell
        return entry

    def _check_max_duration(self, raw_overrides: dict) -> None:
        """`max_duration_ms` is the maximum of a combo-point scaled duration: it needs a positive `duration_ms` (the
        minimum; a permanent or unset duration has nothing to scale from) and has to be greater than it (equal is just
        `duration_ms`, and the core skips the scaling when min == max, so it would be a confusing no-op). -1 is the
        permanent marker, never a maximum. A raw `DurationIndex` override contradicts a declared max (raw_overrides are
        applied last, so the minted ranged row would be an orphan and the spell would keep the raw row), so both
        together raise."""
        label = f"spell {self.id} ({self.name})"
        if "DurationIndex" in raw_overrides:
            raise ValueError(f"{label}: max_duration_ms and raw_overrides' DurationIndex contradict each other "
                             f"(the raw index is applied last and wins, leaving the declared ranged row unused): "
                             f"drop one")
        if self.max_duration_ms < 0:
            raise ValueError(f"{label}: max_duration_ms must be a positive duration, got {self.max_duration_ms} (-1 is "
                             f"the permanent marker, not a maximum)")
        if not self.duration_ms or self.duration_ms <= 0:
            raise ValueError(f"{label}: max_duration_ms needs a positive duration_ms (the minimum), got "
                             f"duration_ms={self.duration_ms!r}")
        if self.max_duration_ms == self.duration_ms:
            raise ValueError(f"{label}: max_duration_ms={self.max_duration_ms} equals duration_ms, which is just "
                             f"duration_ms (the core only scales a duration whose minimum and maximum differ): drop it")
        if self.max_duration_ms < self.duration_ms:
            raise ValueError(f"{label}: max_duration_ms ({self.max_duration_ms}) must be greater than duration_ms "
                             f"({self.duration_ms}), the minimum")

    def _check_pet_owner_scaling(self, raw_overrides: dict) -> None:
        """`pet_owner_scaling` is only meaningful on a pet-bit spell and only without a spell-power half:
        pet spell power is 0 after the hunter rework (Q8), so an `sp_potency` has no server meaning."""
        shares = self.pet_owner_scaling
        if len(shares) != 2 or any(not isinstance(v, (int, float)) or v < 0 for v in shares):
            raise ValueError(
                f"spell {self.id} ({self.name}): pet_owner_scaling must be (rap_pct, sp_pct), two non-negative "
                f"numbers, got {shares!r}"
            )
        if not (raw_overrides.get("SpellClassMask_2", 0) or 0) & PET_FAMILY_BIT:
            raise ValueError(
                f"spell {self.id} ({self.name}): pet_owner_scaling needs the pet bit (SpellClassMask_2 d1 b28, "
                f"0x{PET_FAMILY_BIT:X}) in raw_overrides - without it this is not a pet-cast spell and its "
                f"tooltip's $AP is right as it is"
            )
        if any(e is not None and e.sp_potency for e in self.effects):
            raise ValueError(
                f"spell {self.id} ({self.name}): pet_owner_scaling can't combine with sp_potency - pet spell "
                f"power is 0, so a spell-power half has no server meaning; the spell-power share of the "
                f"owner is already the second number of pet_owner_scaling"
            )

    def _rebase_base_side(self, raw_overrides: dict) -> str:
        """The potency rebase side (lib.potency SIDE_SP / SIDE_AP) a pure base_potency line of this spell takes: one
        with neither sp_potency nor ap_potency, whose own shares can't say (level60-stat-curve S7a). A line with either
        splits by its shares instead and never reads this. From the spell's other potency lines (flat and per combo
        point): attack power only -> AP, spell power only -> SP; neither or both: AP for a melee / ranged damage class
        (DefenseType) or a pet ability scaling on its owner (pet_owner_scaling), else SP."""
        effects = [e for e in self.effects if e is not None]
        # A weapon strike's flat sp_potency bonus is rebase-exempt, so it says nothing about the side
        has_sp = any((e.sp_potency and e.weapon_potency is None) or e.cp_sp_potency for e in effects)
        has_ap = any(e.ap_potency or e.cp_ap_potency for e in effects)
        if has_ap and not has_sp:
            return _potency.SIDE_AP
        if has_sp and not has_ap:
            return _potency.SIDE_SP
        damage_class = raw_overrides.get("DefenseType", 0) or 0
        if damage_class in (SPELL_DAMAGE_CLASS_MELEE, SPELL_DAMAGE_CLASS_RANGED) or self.pet_owner_scaling is not None:
            return _potency.SIDE_AP
        return _potency.SIDE_SP

    def _resolve_potency(self, effect_dicts: list[dict | None], raw_overrides: dict) -> None:
        """Potency system (docs/potency-system.md, PLAN P2 step 2). Runs once per `to_entry()`
        call, only when at least one effect declared `sp_potency`/`ap_potency`/`weapon_potency`.
        Turns those declared inputs into the DBC fields `lib/build.py` already knows how to read
        (no changes to build.py/resolve.py/dbcfmt.py - "Where potency lives"): each potency
        effect's own `base_points`/`points_per_level`/`die_sides` in `effect_dicts`, the spell's
        `BaseLevel`/`MaxLevel`/`EffectBonusMultiplier_N` in `raw_overrides`, the `{pot1}`-style
        placeholders in `raw_overrides`'s description text, and (stashed on `self`, for
        `lib.dsl.registry.spell()` to pick up) the `spell_bonus_data` row (D1/D6 - only emitted
        when some effect has `ap_potency`) and one `spell_potency_correction` row per non-weapon
        potency effect."""
        spell_level = raw_overrides.get("SpellLevel")
        if spell_level is None:
            raise ValueError(
                f"spell {self.id} ({self.name}): a potency effect needs raw_overrides={{'SpellLevel': "
                f"<n>, ...}} - BaseLevel/MaxLevel are then generated to match it (\"BaseLevel must "
                f"equal SpellLevel\", \"MaxLevel stays 0\")."
            )
        raw_overrides["BaseLevel"] = spell_level
        raw_overrides["MaxLevel"] = 0

        resolved_by_index: dict[int, _potency.ResolvedPotency] = {}
        ticks_by_index: dict[int, float] = {}
        base_side = self._rebase_base_side(raw_overrides)
        # D6's engine limit: spell_bonus_data has one direct and one DoT spell-power coefficient
        # for the *whole* spell - once any effect has ap_potency, that row replaces every direct
        # effect's own EffectBonusMultiplier_N, even a sibling effect that's SP-only itself. So
        # every direct potency effect's sp_coefficient must agree (same for periodic), not just
        # the ones that themselves carry ap_potency.
        direct_sp_coeffs: list[float] = []
        dot_sp_coeffs: list[float] = []
        bonus_ap = bonus_ap_dot = None

        for i, (effect, d) in enumerate(zip(self.effects, effect_dicts)):
            if effect is None or not effect.has_potency:
                continue
            index = i + 1  # 1-based, matching Effect_1/2/3 and {pot1}/{pot2}/{pot3}
            if effect.base_points or effect.points_per_level or effect.die_sides != 1:
                raise ValueError(
                    f"spell {self.id} effect {index}: base_points/points_per_level/die_sides are "
                    f"generated for a potency effect - don't set them by hand (PLAN P2 step 2)."
                )
            if effect.weapon_potency is not None:
                if effect.has_cp_potency:
                    raise ValueError(
                        f"spell {self.id} effect {index}: cp_sp_potency/cp_ap_potency can't combine "
                        f"with weapon_potency - no finisher is a weapon strike."
                    )
                # A weapon effect's own flat bonus (if any) is always a one-shot direct hit -
                # "Weapon attacks" describes no periodic weapon-potency shape.
                is_periodic_like = False
                t_ms = None
                pe = _potency.PotencyEffect(weapon_potency=effect.weapon_potency, sp_potency=effect.sp_potency)
            else:
                kind = effect.potency_kind or _potency.KIND_DIRECT
                is_periodic_like = kind in _potency.PERIODIC_LIKE_KINDS
                t_ms = effect.time_basis_ms or (
                    effect.amplitude if is_periodic_like else (self.cast_time_ms or 1500)
                )
                if is_periodic_like and not t_ms:
                    raise ValueError(
                        f"spell {self.id} effect {index}: potency_kind={kind!r} needs a nonzero "
                        f"amplitude (or an explicit time_basis_ms override)."
                    )
                pe = _potency.PotencyEffect(
                    sp_potency=effect.sp_potency, ap_potency=effect.ap_potency, kind=kind, t_ms=t_ms,
                    base_potency=effect.base_potency,
                    rebase_exempt=bool(effect.rebase_exempt) or int(effect.type) in _WEAPON_DAMAGE_EFFECT_TYPES,
                    base_side=base_side,
                )
            resolved = _potency.resolve(pe, spell_level=int(spell_level))
            if resolved.ap_coefficient and uses_ranged_attack_power(int(self.attributes or 0), raw_overrides):
                resolved = dataclasses.replace(resolved, ap_token=_potency.RANGED_AP_TOKEN)
            if self.pet_owner_scaling is not None:
                resolved = dataclasses.replace(
                    resolved, owner_scaling=(float(self.pet_owner_scaling[0]), float(self.pet_owner_scaling[1])),
                )
            resolved_by_index[index] = resolved

            cp_resolved = None
            if effect.has_cp_potency:
                # Same time basis as this effect's own sp_potency/ap_potency (the cast time for a
                # direct finisher, the tick amplitude for a periodic one like Rip) - "the same line
                # and correction" as the flat part, just per combo point. Always resolved as
                # KIND_PERIODIC regardless of the parent effect's own kind: a combo point's worth of
                # damage gets no DieSides roll and no DIRECT_MIN_DIVISOR averaging-up ("no variance
                # roll" - the roll in SpellPotency::Apply only ever touches the flat part, never the
                # per-combo-point addition, matching where stock's own PointsPerComboPoint line
                # lands in CalcValue: after the roll).
                cp_resolved = _potency.resolve(
                    _potency.PotencyEffect(
                        sp_potency=effect.cp_sp_potency, ap_potency=effect.cp_ap_potency,
                        kind=_potency.KIND_PERIODIC, t_ms=t_ms, base_potency=effect.cp_base_potency,
                        base_side=base_side,
                    ),
                    spell_level=int(spell_level),
                )
                raw_overrides[f"EffectPointsPerCombo_{index}"] = 0
            d["base_points"] = resolved.base_points
            d["points_per_level"] = resolved.points_per_level
            d["die_sides"] = resolved.die_sides
            # Bookkeeping only (never a real DBC column - see build_spell_row, which only ever
            # reads named keys off an effect dict): lib.potency_sheet's docs/potency/<class>.md
            # writer reads this back to show potency/coefficients/levels without redoing the math
            # a second time or needing the (long gone, by the time generate.py gets here) Effect
            # object this was resolved from.
            d["_potency"] = dataclasses.asdict(resolved)
            d["_potency"]["spell_level"] = int(spell_level)
            if resolved.owner_scaling is None:
                del d["_potency"]["owner_scaling"]  # keep an unset spell's stash exactly what it was

            if effect.weapon_potency is not None and not effect.sp_potency:
                # Pure weapon percent: no correction and no DBC/spell_bonus_data coefficient - a
                # weapon_potency WITH a flat sp_potency bonus falls through below instead, since the
                # flat part needs both ("Weapon attacks"). It still gets an all-zero MARKER row
                # (potency audit S2, 2026-11-01): SpellPotency::HasRow / IsDeclared is how the core
                # tells a potency-declared strike from a stock one (Rune Strike's 0.15 x AP gate),
                # and a zero row is a no-op in SpellPotency::Apply (no correction, no roll, cp 0).
                self.potency_correction_rows.append({
                    "id": f"{self.id}:{i}",
                    "spell_id": self.id,
                    "effect_index": i,
                    "correction_per_level": 0.0,
                    "breakpoint_level": 0,
                    "variance_pct": 0.0,
                    "cp_line": 0.0,
                    "cp_correction_per_level": 0.0,
                    "cp_ap": 0.0,
                    "comment": f"weapon potency {resolved.total_potency:g} (marker, no correction)",
                    "_weapon_marker": True,
                })
                continue

            raw_overrides[f"EffectBonusMultiplier_{index}"] = resolved.sp_coefficient
            if is_periodic_like and self.duration_ms and pe.t_ms:
                ticks_by_index[index] = max(1.0, round(self.duration_ms / pe.t_ms))
                d["_potency"]["ticks"] = ticks_by_index[index]
            self.potency_correction_rows.append({
                "id": f"{self.id}:{i}",
                "spell_id": self.id,
                "effect_index": i,
                "correction_per_level": resolved.correction_per_level,
                "breakpoint_level": resolved.breakpoint_level,
                "variance_pct": resolved.variance_pct,
                "cp_line": cp_resolved.level60_value if cp_resolved else 0.0,
                "cp_correction_per_level": cp_resolved.correction_per_level if cp_resolved else 0.0,
                "cp_ap": cp_resolved.ap_coefficient if cp_resolved else 0.0,
                "comment": (
                    f"potency {resolved.total_potency:g}, {resolved.t_seconds:g}s"
                    + (f", cp {cp_resolved.total_potency:g}" if cp_resolved else "")
                ),
            })
            (dot_sp_coeffs if is_periodic_like else direct_sp_coeffs).append(resolved.sp_coefficient)
            if effect.ap_potency:
                if is_periodic_like:
                    if bonus_ap_dot is not None and abs(bonus_ap_dot - resolved.ap_coefficient) > 1e-6:
                        raise ValueError(
                            f"spell {self.id}: every periodic effect with ap_potency must share one "
                            f"attack-power coefficient (D6 engine limit on spell_bonus_data.ap_dot_bonus) "
                            f"- got {bonus_ap_dot} and {resolved.ap_coefficient}."
                        )
                    bonus_ap_dot = resolved.ap_coefficient
                else:
                    if bonus_ap is not None and abs(bonus_ap - resolved.ap_coefficient) > 1e-6:
                        raise ValueError(
                            f"spell {self.id}: every direct effect with ap_potency must share one "
                            f"attack-power coefficient (D6 engine limit on spell_bonus_data.ap_bonus) "
                            f"- got {bonus_ap} and {resolved.ap_coefficient}."
                        )
                    bonus_ap = resolved.ap_coefficient

        if bonus_ap is not None or bonus_ap_dot is not None:
            if len(set(round(c, 6) for c in direct_sp_coeffs)) > 1:
                raise ValueError(
                    f"spell {self.id}: this spell has ap_potency, so every direct effect's "
                    f"spell-power coefficient must match (D6 engine limit - spell_bonus_data.direct_bonus "
                    f"is one value for the whole spell, even a sibling effect with no ap_potency of its "
                    f"own) - got {direct_sp_coeffs}."
                )
            if len(set(round(c, 6) for c in dot_sp_coeffs)) > 1:
                raise ValueError(
                    f"spell {self.id}: this spell has ap_potency, so every periodic effect's "
                    f"spell-power coefficient must match (D6 engine limit - spell_bonus_data.dot_bonus "
                    f"is one value for the whole spell) - got {dot_sp_coeffs}."
                )
            # D1: a potency spell with any ap_potency gets a spell_bonus_data row carrying BOTH
            # halves - it never has an AP value with the spell-power columns left at 0, and it
            # replaces the DBC's own EffectBonusMultiplier_N for this spell entirely (the DBC
            # value is still written above for spells with no AP potency at all - harmless, since
            # a spell_bonus_data row simply wins when one exists).
            self.potency_bonus_row = {
                "id": self.id,
                "entry": self.id,
                "direct_bonus": direct_sp_coeffs[0] if direct_sp_coeffs else 0.0,
                "dot_bonus": dot_sp_coeffs[0] if dot_sp_coeffs else 0.0,
                "ap_bonus": bonus_ap or 0.0,
                "ap_dot_bonus": bonus_ap_dot or 0.0,
                "comments": self.name,
            }

        for key in ("Description_Lang_enUS", "AuraDescription_Lang_enUS"):
            text = raw_overrides.get(key)
            if text and "{pot" in text:
                raw_overrides[key] = _potency.expand_placeholders(text, resolved_by_index, ticks_by_index)


@dataclass
class Talent:
    """One `Talent.dbc` row. Field names mirror `source/talents/*.yaml`'s
    `talents:` entries (see its schema comment) exactly."""

    id: int
    tab_id: int
    tier: int
    column: int
    rank_spell_ids: list[int] = field(default_factory=list)
    depends_on: dict | None = None  # {"talent_id": int, "rank": int}
    flags: int = 0
    raw_overrides: dict | None = None

    def to_entry(self) -> dict:
        return {
            "id": self.id,
            "tab_id": self.tab_id,
            "tier": self.tier,
            "column": self.column,
            "rank_spell_ids": list(self.rank_spell_ids),
            "depends_on": dict(self.depends_on) if self.depends_on else None,
            "flags": _int(self.flags),
            "raw_overrides": dict(self.raw_overrides) if self.raw_overrides else None,
        }


@dataclass
class TalentTab:
    """One `TalentTab.dbc` row. Field names mirror `source/talents/*.yaml`'s
    `tabs:` entries exactly, plus one DSL-only field:

    `skill_line` is **not** a real `TalentTab.dbc` column and is deliberately
    left out of `to_entry()`'s output — it's bookkeeping `registry.py`'s
    `granted_by_talent()` reads directly off this object (not off the entry
    dict) to derive a `SkillLineAbility` row for a player-castable talent
    rank in this tab, per `docs/archive/skilllineability-handoff.md`'s "SkillLine
    per class" table (e.g. Mage Frost=6, Fire=8, Arcane=237). Leave it unset
    for a tab whose ranks are never granted-and-player-castable."""

    id: int
    name: str
    class_mask: int = 0
    pet_talent_mask: int = 0
    order_index: int = 0
    spell_icon_id: int = 0
    skill_line: int | None = None
    raw_overrides: dict | None = None

    def to_entry(self) -> dict:
        return {
            "id": self.id,
            "name": self.name,
            "class_mask": _int(self.class_mask),
            "pet_talent_mask": _int(self.pet_talent_mask),
            "order_index": _int(self.order_index),
            "spell_icon_id": _int(self.spell_icon_id),
            "raw_overrides": dict(self.raw_overrides) if self.raw_overrides else None,
        }


@dataclass
class SkillLineAbility:
    """One `SkillLineAbility.dbc` row. Field names mirror
    `source/talents/*.yaml`'s `skill_line_abilities:` entries exactly. See
    `docs/archive/skilllineability-handoff.md` for why this table exists at all -
    Phase 2 of the plan is what stops a source file needing one of these
    hand-added and kept in sync with a `Talent` entry separately."""

    id: int
    skill_line: int
    spell_id: int
    class_mask: int = 0
    race_mask: int = 0
    min_skill_line_rank: int = 1
    acquire_method: int | None = None
    superseded_by: int | None = None
    raw_overrides: dict | None = None

    def to_entry(self) -> dict:
        entry = {
            "id": self.id,
            "skill_line": self.skill_line,
            "spell_id": self.spell_id,
            "class_mask": _int(self.class_mask),
            "race_mask": _int(self.race_mask),
            "min_skill_line_rank": _int(self.min_skill_line_rank),
            "raw_overrides": dict(self.raw_overrides) if self.raw_overrides else None,
        }
        # Typed columns, present only when declared: None keeps the built row exactly as it was before
        # these fields existed (build_skilllineability_row leaves the column at its empty-row 0).
        if self.acquire_method is not None:
            entry["acquire_method"] = _int(self.acquire_method)
        if self.superseded_by is not None:
            entry["superseded_by"] = _int(self.superseded_by)
        return entry
