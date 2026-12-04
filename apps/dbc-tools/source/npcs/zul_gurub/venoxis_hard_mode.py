"""
Zul'Gurub build WP-D2H: High Priest Venoxis's hard mode, Serenity (heroic only; .agents/plans/zul-gurub-build/
zul-gurub-build.HANDOFF.md s3.7.2, s3.5 rules 2, 26, 30 and 32, s7 #28 A; build spec docs/dungeons/zul-gurub-rework.md
"## High Priest Venoxis", "### Hard mode", VX11-VX13, rulings 55-60). WP-D2H owns this file: its spells are
kSpellsVenoxisHardMode 215570-215599 of modules/mod-dungeon-bosses src/ZulGurub/ZulGurubRework.h
(VenoxisHardModeLogic.h names the same ids at the same offsets and holds every number; lib/
test_zul_gurub_venoxis_hard_mode.py pins both sides), its creature 301415 (the top of D2's range 301410-301419). His
two new lines are D2H's rev (data/sql/updates/pending_db_world/rev_venoxis_hard_mode_zul_gurub.sql). The trigger, the
kill slot and the GM arming are S0's (the instance, the altar of Hethiss, `.dbtest zg hardmode venoxis on|off`).

- 301415 Spirit of Venoxis: the freed priest after the Molt (VX11), standing with the raid; casts the Blessing's mark
  (VX13). Friendly, cannot be attacked or selected (a kit helper), the minted alpha 128 copy of his display (V).

Spells. His percent hits are the kit's spell_dungeon_refflat_damage (the percent in hundredths in the effect's value;
the hard mode is heroic only, so no heroic column), ignoring the caster's modifiers, never redirected or reflected (rule
2). The bars are named no-effect casts that nothing interrupts (InterruptFlags 0), cast with the flag that skips the
school lockout, like D2's Holy Nova.

  215570  The Molt            VX11 the 4 s bar at zero (SV 7059, the snake form's flash)
  215571  The Molt            VX11 the burst as Hethiss rises (SV 11510, look only)
  215572  Acid Splash         VX12 the 4 s bar every 40 s after the Molt (SV 712)
  215573  Acid Splash         VX12 30% Nature to everyone fighting (+2 Venom by script)
  215574  Wrath of Hethiss    VX12 +25% damage done a stack, one per Acid Splash (up to 20)
  215575  Blessing of Serenity  VX13 the 5 s heads up on the blessed player (SV 90041)
  215576  Blessing of Serenity  VX13 40% Holy to everyone within 12 yd of them
  215577  Blessing of Serenity  VX13 the Holy Nova on the blessed player (SV 3643, look only)
  215578-215599 spare.
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import (
    ATTR0_NO_ACTIVE_DEFENSE,
    ATTR2_CANT_CRIT,
    ATTR2_IGNORE_LINE_OF_SIGHT,
    ATTR3_NOT_A_PROC,
    self_visual,
)
from lib.dsl.registry import creature_model, creature_template, scripted_by, spell

from ._common import (
    ATTR0_NO_IMMUNITIES,
    ATTR1_NO_REDIRECTION,
    ATTR1_NO_REFLECTION,
    ATTR1_NO_THREAT,
    ATTR3_ALWAYS_HIT,
    ATTR3_IGNORE_CASTER_MODIFIERS,
    ATTR4_NO_CAST_LOG,
    KIT_HELPER,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    cast_bar,
    kit_raw,
)
from ._visuals import (
    DISPLAY_SPIRIT_VENOXIS,
    VX_ACID_SPLASH,
    VX_BLESSING,
    VX_BLESSING_ALT,
    VX_BURST,
    VX_MOLT,
)

_D2H = "Zul'Gurub WP-D2H (Venoxis, Serenity)"

# --- ids (VenoxisHardModeLogic.h Spells and Creatures: the same names at the same offsets; the test pins them) --------

SPELL_MOLT = 215570
SPELL_MOLT_BURST = 215571
SPELL_ACID_SPLASH_BAR = 215572
SPELL_ACID_SPLASH_HIT = 215573
SPELL_WRATH_OF_HETHISS = 215574
SPELL_BLESSING_MARK = 215575
SPELL_BLESSING_HIT = 215576
SPELL_BLESSING_NOVA = 215577

NPC_SPIRIT = 301415

# --- numbers (VenoxisHardModeLogic.h Tune: the test pins each pair) ---------------------------------------------------

MOLT_CAST_MS = 4000
SPLASH_CAST_MS = 4000
SPLASH_HUNDREDTHS = 3000            # 30%
WRATH_PCT = 25                      # a stack
WRATH_MAX_STACKS = 20
BLESSING_MARK_MS = 5000
BLESSING_HUNDREDTHS = 4000          # 40%

# --- engine values (SharedDefines.h) ----------------------------------------------------------------------------------

_TARGET_UNIT_TARGET_ENEMY = 6
_DEFENSE_MAGIC = 1
_SCHOOL_MASK_ALL = 127
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000     # leaving Zul'Gurub drops it
_FACTION_FRIENDLY = 35
_TYPE_NOT_SPECIFIED = 10

_ICON_VENOM_SPIT = 68               # Venom Spit 23862
_ICON_HOLY_NOVA = 70                # Holy Nova 23858
_ICON_TRANSFORM = 149               # Venoxis Transform 23849
_ICON_FRENZY = 95                   # Frenzy 8269

_SCRIPT_EXCLUDED = ('Zul\'Gurub WP-D2H: a percent of the reference row (hundredths in the value) through the kit\'s '
                    'spell_dungeon_refflat_damage')
_DONE_EXCLUDED = 'Zul\'Gurub WP-D2H: Wrath of Hethiss is a flat +25% damage done a stack, not a damage value'
_REFFLAT_DAMAGE = 'spell_dungeon_refflat_damage'

# --- the creature -----------------------------------------------------------------------------------------------------

spirit_301415 = creature_template(
    NPC_SPIRIT, 'Spirit of Venoxis',
    **{**KIT_HELPER, 'faction': _FACTION_FRIENDLY, 'type': _TYPE_NOT_SPECIFIED, 'minlevel': 63, 'maxlevel': 63,
       'rank': 0, 'unit_class': 2},
)
creature_model(NPC_SPIRIT, display_id=DISPLAY_SPIRIT_VENOXIS)


# --- builders ---------------------------------------------------------------------------------------------------------

def _hit(spell_id: int, name: str, school: School, hundredths: int, desc: str, notes: str, *, icon: int):
    """A percent hit of his on one enemy (SCHOOL_DAMAGE), set at launch by spell_dungeon_refflat_damage (the tank row
    on the tank). D2's builder, without the heroic column (the hard mode is heroic only)."""
    s = spell(
        id=spell_id, name=name, school=school, dispel=0, mechanic=0, attributes=ATTR0_NO_ACTIVE_DEFENSE,
        cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0,
        duration_ms=0,
        effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_points=hundredths - 1, die_sides=1,
                        implicit_target_a=_TARGET_UNIT_TARGET_ENEMY, potency_excluded=_SCRIPT_EXCLUDED)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(desc, instant=True, AttributesEx=ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION
                              | ATTR1_NO_THREAT, AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT | ATTR2_CANT_CRIT,
                              AttributesEx3=ATTR3_NOT_A_PROC | ATTR3_ALWAYS_HIT | ATTR3_IGNORE_CASTER_MODIFIERS,
                              AttributesEx4=ATTR4_NO_CAST_LOG, DefenseType=_DEFENSE_MAGIC),
    )
    scripted_by(s, _REFFLAT_DAMAGE)
    return s


# --- VX11 the Molt ----------------------------------------------------------------------------------------------------

molt_215570 = cast_bar(
    SPELL_MOLT, 'The Molt', MOLT_CAST_MS, 'Hethiss sheds the priest.',
    f'{_D2H}, VX11 (ruling 56): the kill is the molt. His first lethal hit leaves him at 1 health (the kit\'s '
    'LethalGuard) and, once he is the snake, this 4 s bar runs with "Ssserenity...at lassst!" (D2\'s group 7) and the '
    'emote (group 9); D2\'s kit holds for it (VenoxisFight::HoldKit). At its end Hethiss rises at 40% of his full '
    'health as the great serpent (the cobra CDI 14558 at object scale 2, s7 #28 A) and the spirit of Venoxis (301415) '
    'stands with the raid. No cleanse. Not interruptible. The snake form\'s flash, SV 7059.',
    icon=_ICON_TRANSFORM, visual=VX_MOLT, school=School.NATURE,
)

molt_burst_215571 = self_visual(
    SPELL_MOLT_BURST, 'The Molt', VX_BURST,
    f'{_D2H}, VX11: the burst on him as Hethiss rises (SV 11510). Look only.',
    icon=_ICON_TRANSFORM, school=School.NATURE,
)

# --- VX12 Acid Splash -------------------------------------------------------------------------------------------------

acid_splash_bar_215572 = cast_bar(
    SPELL_ACID_SPLASH_BAR, 'Acid Splash', SPLASH_CAST_MS, 'Hethiss rears to splash acid over the room.',
    f'{_D2H}, VX12: every 40 s after the Molt, the 4 s bar. At its end everyone fighting takes 215573 and 2 stacks of '
    'Venom, an acid pool lands where he stands (D2\'s cloud set: 6 yd, growing; the tank picks the spot), a pack of '
    'Parasitic Serpents (1 per 5 players) crawls out of it, and he takes a stack of 215574 while his Poison Nova comes '
    '2 s sooner (floor 2 s). Not interruptible. SV 712 (a corrosive splash).',
    icon=_ICON_VENOM_SPIT, visual=VX_ACID_SPLASH, school=School.NATURE,
)

acid_splash_hit_215573 = _hit(
    SPELL_ACID_SPLASH_HIT, 'Acid Splash', School.NATURE, SPLASH_HUNDREDTHS, 'Acid splashes over the room.',
    f'{_D2H}, VX12: everyone fighting him at the bar\'s end, the tank included: 30% of the reference row (the tank '
    'row on the tank), Nature; the script adds 2 stacks of Venom each.',
    icon=_ICON_VENOM_SPIT,
)

wrath_of_hethiss_215574 = spell(
    id=SPELL_WRATH_OF_HETHISS, name='Wrath of Hethiss', school=School.NATURE, dispel=0, mechanic=0,
    attributes=ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_DONE,
                    base_points=WRATH_PCT - 1, die_sides=1, misc_value=_SCHOOL_MASK_ALL,
                    implicit_target_a=TARGET_UNIT_CASTER, potency_excluded=_DONE_EXCLUDED)],
    spell_icon_id=_ICON_FRENZY,
    notes=f'{_D2H}, VX12: "he comes out stronger": +25% damage done a stack, one stack per Acid Splash, added by the '
          'script (DungeonKit::AddStacks). The spec says no cap; rule 26\'s ceiling is 20 stacks (the 20th Splash '
          'falls 800 s after the Molt, past the 8:30 hard enrage at any rate). His percent hits ignore caster '
          'modifiers, so it reaches his melee and Thrash (the tank). No dispel type. Taken off at an evade.',
    raw_overrides=kit_raw('Hethiss grows stronger.', 'Damage done increased by $s1% a stack.', instant=True,
                          CumulativeAura=WRATH_MAX_STACKS, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)

# --- VX13 Blessing of Serenity ----------------------------------------------------------------------------------------

blessing_mark_215575 = spell(
    id=SPELL_BLESSING_MARK, name='Blessing of Serenity', school=School.HOLY, dispel=0, mechanic=0,
    attributes=ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=100.0, duration_ms=BLESSING_MARK_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_HOLY_NOVA,
    notes=f'{_D2H}, VX13: every 20 s after the Molt the spirit of Venoxis (301415) blesses a random fighting player, '
          'with the raid emote (group 10): 5 s of heads up, then they become the Holy Nova (215576 round them, 12 '
          'yd: everyone inside loses all Venom, every pool it touches burns away, and Hethiss heals 10% of his full '
          'health times the share of the raid inside, ruling 60). Bots: a Stack on them for 4 or more Venom (tag '
          '242) and the circle carried to a pool\'s edge that the rest keep out of (tag 245, blue). No dispel. The '
          'shipped Serenity look SV 90041.',
    raw_overrides=kit_raw('The Light of Serenity gathers on you.',
                          'In 5 sec you become the Holy Nova: 12 yd round you, every Venom stack gone. Stand by the '
                          'pools to burn them; every player inside feeds Hethiss.',
                          instant=True, SpellVisualID_1=VX_BLESSING, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx4=ATTR4_NO_CAST_LOG, AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)

blessing_hit_215576 = _hit(
    SPELL_BLESSING_HIT, 'Blessing of Serenity', School.HOLY, BLESSING_HUNDREDTHS, 'The Light burns the venom away.',
    f'{_D2H}, VX13: everyone within 12 yd of the blessed player at the landing, the blessed player and the tank '
    'included: 40% of the reference row (the heroic Holy Nova\'s), Holy; the script then clears their Venom.',
    icon=_ICON_HOLY_NOVA,
)

blessing_nova_215577 = self_visual(
    SPELL_BLESSING_NOVA, 'Blessing of Serenity', VX_BLESSING_ALT,
    f'{_D2H}, VX13: the Holy Nova the blessed player casts on themselves at the landing (Holy Nova 23858\'s SV 3643). '
    'Look only.',
    icon=_ICON_HOLY_NOVA, school=School.HOLY,
)
