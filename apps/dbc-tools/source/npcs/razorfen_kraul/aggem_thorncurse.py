"""
Razorfen Kraul build D3, Aggem Thorncurse (4424) and his Boar Spirits (6021), normal and heroic
(.agents/plans/razorfen-kraul-build/razorfen-kraul-build.HANDOFF.md s3.5 D3 digest, s3.6, s3.8, s3.9 row 4, s10;
build spec docs/dungeons/razorfen-kraul-rework.md "Aggem Thorncurse", S:413-548, rulings 13-16). WP-D3 owns this
file: its spells sit in kSpellsAggem 220550-220589 (modules/mod-dungeon-bosses src/RazorfenKraul/RazorfenKraulRework.h);
AggemLogic.h names the same ids at the same offsets (lib/test_razorfen_kraul_aggem.py pins both sides). No creature of
its own (301884 stays spare): the Boar Spirit 6021 is edited in place (it has no spawns).

- 4424 Aggem Thorncurse: WP-S0's binding (boss_binding: boss_aggem_thorncurse_rework, SmartAI off, the s3.6 normal
  HealthModifier 81.16 for 56,001, immunity 1977, INSTANCE_BIND with both assist flags, detection 12). Faction 152 and
  DamageModifier 1.7 stay stock (his melee is stock on normal). Heroic 430,000 is WP-H's. His spawn 87357 moves to the
  trunk in rev_aggem_thorncurse_razorfen_kraul.sql (rule 95), with his texts.
- 6021 Boar Spirit: S0's binding (npc_rfk_boar_spirit_rework, SmartAI off) plus D3's numbers: HealthModifier 5.0 (4,000
  on the level 27 warrior row, basehp0 800), no XP (an endless summon), both assist flags (rule 29). Charges only, no
  melee (the script never swings). Faction 16, beast, the stock display 4716 and immunity stay. Heroic 60,000 is
  WP-H's (a heroic template through `extra=`: a shared-file request in the D3 report).

Spells. The lanes are resolve copies the registry fires; the thorns and Hoofbeats are script hits (an exact amount:
RefFlatOn with the boss as the owner for players, a percent of the boar's own health for boars). Every damage spell
ignores caster modifiers (rule 2). Nothing is kickable (the summon's bar must land, InterruptFlags 0).

  220550  Thorncurse            AG1 the curse, 12 s (normal): a Curse, the thorn wreath and red tint on the carrier
  220551  Thorncurse            AG1 heroic: never ends by itself, a stack per 4 s (the counter is 1 + gained)
  220552  Thorncurse            AG1 a friend within 5 yd of a carrier: 8% / 10% + 2% a stack (script hit, Nature)
  220553  Thorncurse            AG1 heroic: the carrier's own, 1% a stack (script hit, Nature)
  220554  Thorncurse            AG1 a boar within 5 yd: 20% / 20% + 5% a stack of its health (script hit, Nature)
  220555  Summon Boar Spirit    AG2 the 1.5 s bar (copy of 8286's look, rule 84; must land)
  220556  Boar Spirit           AG3 the roar at its mark, on the boar itself (V AG_WINDUP, SV 519)
  220557  Boar Charge           AG3 the 4 yd lane's hit, 40% / 60% and Weakened (resolve copy, Physical)
  220558  Boar Charge           AG3 the streak on the charging boar (V AG_CHARGE, SV 867)
  220559  Dazed                 AG3 3 s at the lane's end (V AG_DAZE, SV 399 state)
  220560  Hoofbeats             AG4 each charge's end: 3% / 5% to everyone (script hit, Nature)
  220561  Hoofbeats             AG4 the ground shake (V AG_HOOF, SV 858)
  220562  Thorncurse            AG1 a boar slain by thorns: the spirit freed (V AG_FREED, SV 4343)
  220563  Spirit Hide           AG5 heroic: shown on each boar; the script cuts non-thorn damage by 75%
  220564-220589 spare.

Visual ids are WP-V's (._visuals; every look is unconfirmed until seen in game).
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import (
    ATTR1_NO_REDIRECTION,
    ATTR1_NO_REFLECTION,
    ATTR1_NO_THREAT,
    ATTR2_CANT_CRIT,
    ATTR2_IGNORE_LINE_OF_SIGHT,
    ATTR3_ALWAYS_HIT,
    ATTR3_NOT_A_PROC,
    TARGET_UNIT_TARGET_ENEMY,
)
from lib.dsl.registry import creature_template_columns, spell

from ._common import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR0_NO_IMMUNITIES,
    ATTR3_IGNORE_CASTER_MODIFIERS,
    ATTR4_NO_CAST_LOG,
    FLAGS_EXTRA_DONT_CALL_ASSISTANCE,
    FLAGS_EXTRA_IGNORE_ALL_ASSISTANCE_CALLS,
    FLAGS_EXTRA_NO_XP,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    add_binding,
    aura_text,
    boss_binding,
    boss_emote,
    kit_raw,
    resolve_copy,
    self_visual,
    yell,
)
from ._visuals import AG_CHARGE, AG_DAZE, AG_FREED, AG_HOOF, AG_SUMMON, AG_THORN_STATE, AG_THORN_TINT, AG_WINDUP

_D3 = 'Razorfen Kraul build WP-D3 (Aggem Thorncurse)'

# --- ids (AggemLogic.h AggemSpells: the same names at the same offsets) -----------------------------------------------

AGGEM_THORNCURSE = 4424
BOAR_SPIRIT = 6021

SPELL_AG_THORNCURSE = 220550
SPELL_AG_THORNCURSE_H = 220551
SPELL_AG_THORNS_FRIEND = 220552
SPELL_AG_THORNS_SELF = 220553
SPELL_AG_THORNS_BOAR = 220554
SPELL_AG_SUMMON_CAST = 220555
SPELL_AG_WINDUP_LOOK = 220556
SPELL_AG_CHARGE_HIT = 220557
SPELL_AG_CHARGE_LOOK = 220558
SPELL_AG_DAZED = 220559
SPELL_AG_HOOFBEATS = 220560
SPELL_AG_HOOF_LOOK = 220561
SPELL_AG_FREED_LOOK = 220562
SPELL_AG_SPIRIT_HIDE = 220563
SPELLS_USED = 14

# --- numbers (AggemLogic.h Tune; the test pins them) ------------------------------------------------------------------

CURSE_NORMAL_MS = 12000             # Tune::kCurseNormalMs
SUMMON_CAST_MS = 1500               # Tune::kSummonCastMs
DAZE_MS = 3000                      # Tune::kDazeMs
AURA_STACK_CEILING = 255            # Tune::kAuraStackCeiling
BOAR_HEALTH_MODIFIER = 5.0          # 4,000 on the level 27 warrior row (basehp0 800, SELECT 2026-12-10)

# --- texts (creature_text 4424, all new; AggemLogic.h AggemTexts; S:519-521). The hand rev
# rev_aggem_thorncurse_razorfen_kraul.sql carries creature_text_sql(AGGEM_THORNCURSE, TEXTS, TEXT_COMMENT) verbatim
# (the DT test checks it).

TEXTS = [
    yell(0, 'The thorns remember blood. Give them yours!'),
    boss_emote(1, '%s curses $N with thorns!'),
    yell(2, 'My thorns! On my own kin!'),
    yell(3, 'Agamaggan... take me...'),
]
TEXT_COMMENT = 'Aggem Thorncurse (Razorfen Kraul build D3)'

# --- engine values (SharedDefines.h) ----------------------------------------------------------------------------------

_DISPEL_CURSE = 2
_DMG_CLASS_MAGIC = 1
_ATTR2_DO_NOT_RESET_COMBAT_TIMERS = 0x00020000  # the bar every 15 s leaves his swing timer alone
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000

_SCRIPT_EXACT = (f'{_D3}: an exact amount from the script (CastCustomSpell base point 0, RefFlatOn or the boar\'s '
                 'health)')

_ICON = 1


# --- helpers ----------------------------------------------------------------------------------------------------------

def _script_hit(*, spell_id: int, name: str, desc: str, notes: str):
    """A Nature hit whose amount the script sets (the Kresh / Dire Maul _script_hit pattern): single target, no threat,
    always hits, cannot crit, ignores the caster's modifiers and line of sight."""
    return spell(
        id=spell_id, name=name, school=School.NATURE, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
        mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
        effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_points=0, die_sides=0,
                        implicit_target_a=TARGET_UNIT_TARGET_ENEMY, potency_excluded=_SCRIPT_EXACT)],
        spell_icon_id=_ICON, notes=notes,
        raw_overrides=kit_raw(desc, instant=True, AttributesEx=ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION
                              | ATTR1_NO_THREAT, AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT | ATTR2_CANT_CRIT,
                              AttributesEx3=ATTR3_NOT_A_PROC | ATTR3_ALWAYS_HIT | ATTR3_IGNORE_CASTER_MODIFIERS,
                              AttributesEx4=ATTR4_NO_CAST_LOG, DefenseType=_DMG_CLASS_MAGIC),
    )


def _curse(spell_id: int, heroic: bool):
    which = 'heroic' if heroic else 'normal'
    extra = {'CumulativeAura': AURA_STACK_CEILING} if heroic else {}
    return spell(
        id=spell_id, name='Thorncurse', school=School.NATURE, dispel=_DISPEL_CURSE, mechanic=0,
        attributes=ATTR0_AURA_IS_DEBUFF, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
        mana_cost_pct=0, range_yards=100.0, duration_ms=-1 if heroic else CURSE_NORMAL_MS,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                        implicit_target_a=TARGET_UNIT_TARGET_ANY)],
        spell_icon_id=_ICON,
        notes=f'{_D3}, AG1 ({which}): the carrier\'s curse. Aggem casts it (triggered) every 20 s from 8 s on a random '
              'player (normal never the tank, heroic anyone), two from 50%. The script ticks the thorns every second '
              'from it (220552-220554): a dummy aura, no periodic of its own. A Curse (Dispel 2): removing it is the '
              'players\' trade (the boars live); the bots never cure it (a held dispel entry in his descriptor). '
              + ('Heroic: never ends by itself; the script sets its counter to 1 + the gained stacks (one per 4 s, '
                 'no cap: ruling 16; the client counter tops at 255, logged); a thorn kill or a dispel removes it. '
                 if heroic else 'Normal: 12 s. ')
              + 'V AG_THORN_STATE (SV 7460, Thorns\' wreath) in slot 1 and AG_THORN_TINT (SV 855, Curse of Thorns\' '
              'tint) in slot 2 [unverified: two slots together]. Dropped on a map change; cleared at every end of the '
              'pull.',
        raw_overrides=kit_raw('Cursed with thorns that tear at allies and boar spirits alike.',
                              aura_text('Thorns tear at nearby allies and boar spirits.'), CastingTimeIndex=1,
                              SpellVisualID_1=AG_THORN_STATE, SpellVisualID_2=AG_THORN_TINT,
                              AttributesEx=ATTR1_NO_THREAT, AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT,
                              AttributesEx4=ATTR4_NO_CAST_LOG, AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP, **extra),
    )


def _boar_aura(spell_id: int, name: str, duration_ms: int, desc: str, aura_desc: str, notes: str, visual: int = 0):
    """A dummy aura the boar puts on itself (shown, no effect of its own), no mechanic, never dispelled."""
    raw = kit_raw(desc, aura_text(aura_desc), instant=True, AttributesEx=ATTR1_NO_THREAT,
                  AttributesEx4=ATTR4_NO_CAST_LOG)
    if visual:
        raw['SpellVisualID_1'] = visual
    return spell(
        id=spell_id, name=name, school=School.NORMAL, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
        cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
        duration_ms=duration_ms,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                        implicit_target_a=TARGET_UNIT_CASTER)],
        spell_icon_id=_ICON, notes=notes, raw_overrides=raw,
    )


# --- the units --------------------------------------------------------------------------------------------------------

aggem_thorncurse_4424 = creature_template_columns(AGGEM_THORNCURSE, **boss_binding(AGGEM_THORNCURSE))
boar_spirit_6021 = creature_template_columns(BOAR_SPIRIT, **add_binding(
    BOAR_SPIRIT, HealthModifier=BOAR_HEALTH_MODIFIER,
    flags_extra=FLAGS_EXTRA_NO_XP | FLAGS_EXTRA_DONT_CALL_ASSISTANCE | FLAGS_EXTRA_IGNORE_ALL_ASSISTANCE_CALLS))

# --- AG1 Thorncurse ---------------------------------------------------------------------------------------------------

thorncurse_220550 = _curse(SPELL_AG_THORNCURSE, heroic=False)
thorncurse_heroic_220551 = _curse(SPELL_AG_THORNCURSE_H, heroic=True)

thorns_friend_220552 = _script_hit(
    spell_id=SPELL_AG_THORNS_FRIEND, name='Thorncurse', desc='Torn by an ally\'s thorns.',
    notes=f'{_D3}, AG1: every second, every other player within 5 yd (z within 5) of a carrier, other carriers too: '
          '8% (heroic 10% + 2% per gained stack) of the reference row per carrier (the tank row on the tank). Aggem '
          'is the caster. Lingering, no Weakened (Build spec).',
)

thorns_self_220553 = _script_hit(
    spell_id=SPELL_AG_THORNS_SELF, name='Thorncurse', desc='The thorns turn inward.',
    notes=f'{_D3}, AG1 heroic: every second, 1% of the reference row per gained stack to the carrier (no cap). Aggem '
          'is the caster.',
)

thorns_boar_220554 = _script_hit(
    spell_id=SPELL_AG_THORNS_BOAR, name='Thorncurse', desc='Thorns shred a boar spirit.',
    notes=f'{_D3}, AG1: every second, each Boar Spirit within 5 yd of a carrier loses 20% (heroic 20% + 5% per '
          'gained stack) of its own maximum health per carrier: dead in 5 s beside one. Cast by the carrier on the '
          'boar (triggered; the boss cannot hurt his own kin), so the kill is the carrier\'s; the script announces '
          'the exact amount to the boar first, so the heroic 75% cut (AG5) never touches it. A thorn kill yells once a '
          '10 s and, on heroic, cleanses every carrier whose thorns were on that boar.',
)

# --- AG2 Summon Boar Spirit -------------------------------------------------------------------------------------------

summon_cast_220555 = spell(
    id=SPELL_AG_SUMMON_CAST, name='Summon Boar Spirit', school=School.NATURE, cast_time_ms=SUMMON_CAST_MS,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=0,
    effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON,
    notes=f'{_D3}, AG2: the 1.5 s bar at the pull and every 15 s (heroic 12 s); the script summons the boar (6021) at '
          'the room\'s edge as it lands (the kit\'s BarLatch, rule 86). A copy of Summon Boar Spirit 8286\'s look '
          '(rule 84; V AG_SUMMON, SV 878), never the stock row (its summon effect is the script\'s). Must land: not '
          'kickable (InterruptFlags 0) and he is stun immune; a lost bar retries. Leaves his swing timer alone.',
    raw_overrides=kit_raw('Calls a boar spirit from the thorns.', InterruptFlags=0, PreventionType=0,
                          SpellVisualID_1=AG_SUMMON, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx2=_ATTR2_DO_NOT_RESET_COMBAT_TIMERS, AttributesEx4=ATTR4_NO_CAST_LOG),
)

# --- AG3 the lanes ----------------------------------------------------------------------------------------------------

windup_look_220556 = self_visual(
    SPELL_AG_WINDUP_LOOK, 'Boar Spirit', AG_WINDUP,
    f'{_D3}, AG3: the boar\'s roar as it marks a lane, cast on the boar itself (V AG_WINDUP, SV 519: never the charge, '
    'never at a target). Visual only.',
)

charge_hit_220557 = resolve_copy(
    SPELL_AG_CHARGE_HIT, 'Boar Charge', School.NORMAL, 'Trampled by a charging boar spirit.',
    f'{_D3}, AG3: the 4 yd lane from the boar through a random player (the tank included) to the room\'s edge or the '
    'first wall: 40% (heroic 60%) of the reference row to everyone in it as the 2.5 s warning ends (the tank row on '
    'the tank), and Weakened (the registry, tag 781). Copy of the resolve spell (Physical).',
)

charge_look_220558 = self_visual(
    SPELL_AG_CHARGE_LOOK, 'Boar Charge', AG_CHARGE,
    f'{_D3}, AG3: the streak on the charging boar (V AG_CHARGE, SV 867: Charge\'s). Visual only.',
)

dazed_220559 = _boar_aura(
    SPELL_AG_DAZED, 'Dazed', DAZE_MS, 'Dazed by its own charge.', 'Dazed.',
    f'{_D3}, AG3: 3 s where the charge stopped (V AG_DAZE, SV 399: its state swirl). A dummy, no mechanic: the boar '
    'stands still because the script holds it, never a stun the immunity set strips. The carriers\' bots Stack on a '
    'standing boar (tag 782).',
    visual=AG_DAZE,
)

# --- AG4 Hoofbeats ----------------------------------------------------------------------------------------------------

hoofbeats_220560 = _script_hit(
    spell_id=SPELL_AG_HOOFBEATS, name='Hoofbeats', desc='The ground shakes under a boar spirit\'s charge.',
    notes=f'{_D3}, AG4: each charge\'s end, 3% (heroic 5%) of the reference row to everyone in the fight (the tank row '
          'on the tank). Unavoidable, no Weakened (a healer check: more boars, more Hoofbeats). Nature, so armor does '
          'not bend it. Aggem is the caster.',
)

hoof_look_220561 = self_visual(
    SPELL_AG_HOOF_LOOK, 'Hoofbeats', AG_HOOF,
    f'{_D3}, AG4: the ground shake on the boar at the charge\'s end (V AG_HOOF, SV 858). Visual only.',
)

freed_look_220562 = self_visual(
    SPELL_AG_FREED_LOOK, 'Thorncurse', AG_FREED,
    f'{_D3}, AG1: a boar about to die to thorns, the spirit freed (V AG_FREED, SV 4343). Visual only.',
)

# --- AG5 heroic: Spirit Hide ------------------------------------------------------------------------------------------

spirit_hide_220563 = _boar_aura(
    SPELL_AG_SPIRIT_HIDE, 'Spirit Hide', -1, 'Only thorns cut a boar spirit deep.',
    'Only thorns cut deep.',
    f'{_D3}, AG5 heroic: shown on every Boar Spirit; the script (DamageTaken) cuts every hit but the thorns by 75% '
    '(the heroic body 60,000 is H\'s). A dummy so no school, dispel or immunity reads it.',
)
