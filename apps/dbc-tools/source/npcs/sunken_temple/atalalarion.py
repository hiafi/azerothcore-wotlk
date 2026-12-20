"""
Sunken Temple build D7, Atal'alarion (8580) (.agents/plans/sunken-temple-build/sunken-temple-build.HANDOFF.md s3.5
D7, s3.6; build spec docs/dungeons/sunken-temple-rework.md S:1547-1818). WP-D7 owns this file: its spells sit in
224240-224309, its creatures in 302190-302194; GOs 301623-301628 (modules/mod-dungeon-bosses
src/SunkenTemple/SunkenTempleRework.h). The C++ names the same ids at the same offsets (AtalalarionLogic.h);
lib/test_sunk_atalalarion.py checks both.

- 8580 Atal'alarion: WP-S0's binding below (boss_binding: the boss script, SmartAI off, the s3.6 normal
  HealthModifier, immunity 1977 (CLEAR2: the Wailing Caverns row, 1982 plus SNARE and ROOT), INSTANCE_BIND with
  both assist flags, detection 12): warrior 49 base 2,138 x 173.059 = 370,001; the stock DamageModifier, level, rank
  and faction stay. One creature_template_columns call per entry (never declare it twice). The S0 rev keeps his spawn
  34521 at kAtalalarionSpawn and makes it phase 1, still, no path; the instance summons the Idol of Hakkar where he
  falls (rule 161). The D7 rev (rev_atalalarion_sunken_temple.sql) drops his stock SmartAI rows 1-7 and their
  condition, adds the seal circle GameObject 301623 and his new texts (groups 2-8; 0 and 1 stay stock).
- 302190 Chain Stalker: the chain's two ends (kit helper, the invisible stalker): one above the statue channels the
  chain at him (Bound) or at a second one in the empty seal (a missed chain).

Spells (224240-224252):
  224240  Chain of the Atal'ai  the chain: a Chain Stalker's channel (SV 12293), 6.5 s (the script despawns it)
  224241  Bound                 on him 6 s: 30% more damage taken (SV 1507); the hold and the 2 s stun are scripted
  224242  Chain of the Atal'ai  the bind's roar (resolve copy, Nature): 10% (heroic 15%) to everyone
  224243  Chain of the Atal'ai  a missed chain's lash (resolve copy, Shadow): 25% (heroic 50%) to everyone
  224244  Unbound               on him, one stack a missed chain (the script's number; the aura is the label)
  224245  Fury                  heroic, on him: stacks show the percent (SV 870; the script's number)
  224246  Ground Tremor         the 3 s bar (not kickable; SV 94217)
  224247  Ground Tremor         the RunOut's hit (resolve copy, Physical): 50% (heroic 75%)
  224248  Ground Tremor         the RunOut's rider: a 2 s stun
  224249  Sweeping Slam         the 2 s bar (not kickable; SV 2717)
  224250  Sweeping Slam         the Frontal's hit (resolve copy, Physical): 40% (heroic 50%) + Weakened + the throw
  224251  Sweeping Slam         the tank's own hit (script amount, Physical)
  224252  Let the Blood Flow    the bleed: every 2 s for 12 s (script amount, Physical, a bleed)

Stock 12887 (Sweeping Slam) and 6524 (Ground Tremor) are no longer cast (never redeclared). Visual ids are V's picks
from ._visuals (AT_*; the stalker is the shared invisible stalker).
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import (
    ATTR0_DO_NOT_DISPLAY,
    ATTR1_NO_THREAT,
    ATTR2_IGNORE_LINE_OF_SIGHT,
    ATTR3_ALWAYS_HIT,
    RESOLVE_RAW,
    TARGET_UNIT_TARGET_ENEMY,
)
from lib.dsl.registry import creature_model, creature_template, creature_template_columns, spell

from ._common import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR0_NO_IMMUNITIES,
    ATTR3_IGNORE_CASTER_MODIFIERS,
    ATTR4_NO_CAST_LOG,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    TEXT_TYPE_BOSS_EMOTE,
    TYPE_NOT_SPECIFIED,
    _line,
    aura_text,
    boss_binding,
    boss_emote,
    cast_bar,
    kit_creature,
    kit_helper,
    kit_raw,
    resolve_copy,
    say,
    yell,
)
from ._visuals import (
    AT_BOUND,
    AT_CHAIN,
    AT_ENRAGE,
    AT_GROUND_TREMOR,
    AT_REND_MARK,
    AT_SWEEPING_SLAM,
    DISPLAY_INVISIBLE_STALKER,
)

_D7 = 'Sunken Temple build WP-D7 (Atal\'alarion)'

ATALALARION = 8580
NPC_CHAIN_STALKER = 302190

SPELL_CHAIN_BEAM = 224240
SPELL_BOUND = 224241
SPELL_ROAR = 224242
SPELL_LASH = 224243
SPELL_UNBOUND = 224244
SPELL_FURY = 224245
SPELL_TREMOR_BAR = 224246
SPELL_TREMOR = 224247
SPELL_TREMOR_STUN = 224248
SPELL_SLAM_BAR = 224249
SPELL_SLAM = 224250
SPELL_SLAM_TANK = 224251
SPELL_BLEED = 224252
SPELLS_USED = 13

# The C++ Tune (AtalalarionLogic.h); the DT test reads both.
BOUND_MS = 6000                     # Tune::kBoundMs
BOUND_TAKEN_PCT = 30                # Tune::kBoundTakenPct
TREMOR_CAST_MS = 3000               # Tune::kTremorCastMs
TREMOR_STUN_MS = 2000               # Tune::kTremorStunMs
SLAM_CAST_MS = 2000                 # Tune::kSlamCastMs
BLEED_MS = 12000                    # Tune::kBleedMs
BLEED_TICK_MS = 2000                # Tune::kBleedTickMs
AURA_STACK_CAP = 255                # Tune::kAuraStackCap

LEVEL = 49
FACTION_ATALALARION = 37            # his stock faction (SELECT 2026-12-19); kit_helper sets 14 on the helper

TEXTS = [
    _line(2, 'A statue above begins to glow. A chain is coming for %s!', TEXT_TYPE_BOSS_EMOTE),
    yell(3, 'Chains! Always their chains!'),
    yell(4, 'You cannot hold me!'),
    boss_emote(5, '%s raises his fists. Get away from him!'),
    yell(6, 'Let the blood flow!'),
    yell(7, 'The last one. Now nothing holds me.'),
    say(8, 'They should have... thrown away the key.'),
]
TEXT_COMMENT = 'Atal\'alarion (Sunken Temple build D7)'

_ATTR1_IS_CHANNELED = 0x00000004            # SPELL_ATTR1_IS_CHANNELED (the chain)
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000     # SpellDefines.h AURA_INTERRUPT_FLAG_CHANGE_MAP: leaving the map
_SCHOOL_MASK_ALL = 127
_MECHANIC_STUN = 12
_MECHANIC_BLEED = 15
_DEFENSE_MELEE = 2
_CAST_RANGE = 100.0
_SCRIPT_BASE_POINT = f'{_D7}: an exact amount from the script (CastCustomSpell base point 0, RefFlatOn)'
_SCRIPT_HIT_RAW = {k: v for k, v in RESOLVE_RAW.items() if k != 'CastingTimeIndex'}

# Stock icons (the stock Spell.dbc SpellIconID of the named spell, SELECT through lib.state 2026-12-19)
_ICON_CHAIN = 27                    # Shackle Undead 9484
_ICON_TREMOR = 66                   # Ground Tremor 6524 (the stock spell it replaces)
_ICON_SLAM = 166                    # Sweeping Slam 12887 (the stock spell it replaces)
_ICON_BLEED = 108                   # Rend Flesh 3147
_ICON_FURY = 95                     # Enrage 8599


def _helper() -> dict:
    return {**kit_helper(kit_creature(faction=FACTION_ATALALARION, type=TYPE_NOT_SPECIFIED)), 'minlevel': LEVEL,
            'maxlevel': LEVEL, 'rank': 0, 'unit_class': 1, 'ScriptName': ''}


def _self_buff(spell_id: int, name: str, duration_ms: int, effects: list, desc: str, aura_desc: str, notes: str, *,
               icon: int, visual: int = 0, debuff: bool = False, stacks: int = 0):
    """An aura he puts on himself (AddAura): lands through his immunity row (NO_IMMUNITIES), no threat, CHANGE_MAP.
    The aura text is number-free (rule 99)."""
    overrides = kit_raw(desc, aura_text(aura_desc), instant=True, AttributesEx=ATTR1_NO_THREAT,
                        AttributesEx4=ATTR4_NO_CAST_LOG, AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP)
    if visual:
        overrides['SpellVisualID_1'] = visual
    if stacks:
        overrides['CumulativeAura'] = stacks
    return spell(
        id=spell_id, name=name, school=School.NORMAL, dispel=0, mechanic=0,
        attributes=ATTR0_NO_IMMUNITIES | (ATTR0_AURA_IS_DEBUFF if debuff else 0), cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=duration_ms,
        effects=effects, spell_icon_id=icon, notes=notes, raw_overrides=overrides,
    )


# --- the units --------------------------------------------------------------------------------------------------------

atalalarion_8580 = creature_template_columns(ATALALARION, **boss_binding(ATALALARION))

chain_stalker_302190 = creature_template(NPC_CHAIN_STALKER, 'Chain Stalker', **_helper())
creature_model(NPC_CHAIN_STALKER, display_id=DISPLAY_INVISIBLE_STALKER)

# --- Chain of the Atal'ai ---------------------------------------------------------------------------------------------

chain_beam_224240 = spell(
    id=SPELL_CHAIN_BEAM, name='Chain of the Atal\'ai', school=School.NORMAL, dispel=0, mechanic=0,
    attributes=ATTR0_DO_NOT_DISPLAY | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=_CAST_RANGE, duration_ms=BOUND_MS + 500,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_CHAIN,
    notes=f'{_D7}: the chain falling from a statue: a Chain Stalker 302190 four yards above the statue\'s base '
          'channels it (triggered) at him when he is Bound (6 s) or at a second stalker in the empty seal when the '
          'chain misses (the stalkers despawn after 2 s). V AT_CHAIN = Spear Chain Beam\'s SV 12293 (chain 667, about '
          '50 yd; the statue is 41 yd above the pit). Look only (Chains of Kel\'Thuzad 28410 is V\'s WRONG pick).',
    raw_overrides=kit_raw(CastingTimeIndex=1, InterruptFlags=0, ChannelInterruptFlags=0, PreventionType=0,
                          SpellVisualID_1=AT_CHAIN, AttributesEx=_ATTR1_IS_CHANNELED | ATTR1_NO_THREAT,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

bound_224241 = _self_buff(
    SPELL_BOUND, 'Bound', BOUND_MS,
    [Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_TAKEN, base_points=BOUND_TAKEN_PCT,
            die_sides=0, misc_value=_SCHOOL_MASK_ALL, implicit_target_a=TARGET_UNIT_CASTER,
            potency_excluded='Bound: a flat 30% more damage taken, not a damage or heal value')],
    'A chain of the Atal\'ai holds him.', 'Held by a chain. Takes more damage.',
    f'{_D7}: a chain caught him in its seal: 6 s, 30% more damage taken from every school (the group\'s burst '
    'window). The hold (rooted 6 s) and the stun (the first 2 s: no melee, no cast) are the script\'s '
    '(Unit::SetControlled): his immunity row 1977 refuses a stun aura, and rule 17 wants the bind to work. He puts it '
    'on himself (AddAura); NO_IMMUNITIES. V AT_BOUND = Shackle Undead\'s State SV 1507 (Chains of Kel\'Thuzad 28410 '
    'is V\'s WRONG pick).',
    icon=_ICON_CHAIN, visual=AT_BOUND, debuff=True,
)

roar_224242 = resolve_copy(
    SPELL_ROAR, 'Chain of the Atal\'ai', School.NATURE, 'He roars against the chain.',
    f'{_D7}: the bind\'s roar: a RegistryHit on every player in the fight (live tag 1545), 10% (heroic 15%) of the '
    'reference row, the tank row on the tank, no Weakened; grown by Unbound (normal, decision 59) and on heroic by '
    'Unbound (Fury is cleared by the bind first). A copy of the mod-boss-mechanics resolve spell (Nature).',
    icon=_ICON_CHAIN,
)

lash_224243 = resolve_copy(
    SPELL_LASH, 'Chain of the Atal\'ai', School.SHADOW, 'The chain lashes the pit.',
    f'{_D7}: a missed chain: a RegistryHit on every player in the fight (live tag 1541), 25% (heroic 50%) of the '
    'reference row, the tank row on the tank, no Weakened (a group failure; Unbound is the lasting cost). Normal: '
    'never grown; heroic: through Fury and Unbound (rule 148). A copy of the mod-boss-mechanics resolve spell '
    '(Shadow).',
    icon=_ICON_CHAIN,
)

unbound_224244 = _self_buff(
    SPELL_UNBOUND, 'Unbound', -1,
    [Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, implicit_target_a=TARGET_UNIT_CASTER)],
    'No chain holds him.', 'A chain missed him. Deals more damage.',
    f'{_D7}: one stack for every missed chain: +10% damage a stack (normal 5 at most: his melee, the roar and the '
    'bleed, decision 59; heroic no cap: everything). The script keeps the number (AtalalarionLogic.h '
    'UnboundBonusPct) and grows his melee (DamageDealt) and every hit at its registration (BuffedPct, rule 148); the '
    'aura is the label (its stacks the count). Until the fight ends. No visual.',
    icon=_ICON_CHAIN, stacks=AURA_STACK_CAP,
)

fury_224245 = _self_buff(
    SPELL_FURY, 'Fury', -1,
    [Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, implicit_target_a=TARGET_UNIT_CASTER)],
    'He rages against his chains.', 'Enraged. Deals more damage the longer no chain holds him.',
    f'{_D7}: heroic only: +2% damage for every whole second since the last bind (the pull before the first), no cap by '
    'design (a technical ceiling of 1000%, logged once, RB-121). A bind clears it. The script keeps the number '
    '(AtalalarionLogic.h FuryPct) and grows every hit (melee in DamageDealt, the rest through BuffedPct at '
    'registration, rule 148); the aura\'s stacks show the percent (at most 255). V AT_ENRAGE = SV 870 (Enrage '
    '8599\'s).',
    icon=_ICON_FURY, visual=AT_ENRAGE, stacks=AURA_STACK_CAP,
)

# --- Ground Tremor ----------------------------------------------------------------------------------------------------

tremor_bar_224246 = cast_bar(
    SPELL_TREMOR_BAR, 'Ground Tremor', TREMOR_CAST_MS, 'Shakes the ground around him.',
    f'{_D7}: at 6 s of each 20 s cycle, the 3 s bar with the boss emote (group 5; live bar id 1546). The 20 yd RunOut '
    'from him (tag 1542) is registered as it starts and lands as it ends. Not interruptible (InterruptFlags 0: his '
    'one kick is the hard mode\'s taken Volley). V AT_GROUND_TREMOR = SV 94217 (SV 858 on anim 16 with a dust ring; '
    'TrollDire has no anim 32). Replaces Ground Tremor 6524 (an instant 2 s stun).',
    icon=_ICON_TREMOR, visual=AT_GROUND_TREMOR,
)

tremor_224247 = resolve_copy(
    SPELL_TREMOR, 'Ground Tremor', School.NORMAL, 'The ground heaves under everyone near him.',
    f'{_D7}: the RunOut\'s hit (20 yd from him, measured from the owner, on every player in the fight, the tank '
    'included; tag 1542): 50% (heroic 75%) of the reference row, the tank row on the tank, and the 2 s stun 224248 '
    'as the rider; no Weakened (the stun is the cost). Heroic through Fury and Unbound (rule 148). A copy of the '
    'mod-boss-mechanics resolve spell (Physical).',
    icon=_ICON_TREMOR,
)

tremor_stun_224248 = spell(
    id=SPELL_TREMOR_STUN, name='Ground Tremor', school=School.NORMAL, dispel=0, mechanic=_MECHANIC_STUN,
    attributes=ATTR0_AURA_IS_DEBUFF, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=_CAST_RANGE, duration_ms=TREMOR_STUN_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_STUN, mechanic=_MECHANIC_STUN,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_TREMOR,
    notes=f'{_D7}: the Tremor\'s rider on everyone it hits: a 2 s stun (Mechanic 12: a stun breaker or immunity '
          'ends or refuses it). Not dispellable.',
    raw_overrides=kit_raw('Stunned by the tremor.', aura_text('Stunned.'), CastingTimeIndex=1,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT,
                          AttributesEx4=ATTR4_NO_CAST_LOG, AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)

# --- Sweeping Slam ----------------------------------------------------------------------------------------------------

slam_bar_224249 = cast_bar(
    SPELL_SLAM_BAR, 'Sweeping Slam', SLAM_CAST_MS, 'Sweeps his fists across his front.',
    f'{_D7}: at 12 s of each cycle, the 2 s bar (live bar id 1547). The 90 degree, 10 yd Frontal (tag 1543, the tank '
    'exempt) and the bot tank\'s Spot toward the next seal (tag 1544) are registered as it starts; as it lands the '
    'tank takes its own hit (224251) and is thrown 20 yd. Not interruptible. V AT_SWEEPING_SLAM = SV 2717 (Sweeping '
    'Slam 12887\'s). Replaces 12887 (a 2 yd knock up).',
    icon=_ICON_SLAM, visual=AT_SWEEPING_SLAM,
)

slam_224250 = resolve_copy(
    SPELL_SLAM, 'Sweeping Slam', School.NORMAL, 'A sweep of his fists hurls everyone in front of him away.',
    f'{_D7}: the Frontal\'s hit (a 90 degree, 10 yd cone in front of him, the tank exempt; tag 1543): 40% (heroic '
    '50%) of the reference row with Weakened; the script then throws each of them 20 yd straight away from him (S0 '
    'ThrowFrom, kept 46 yd from the pit\'s center and short of a wall). Heroic through Fury and Unbound (rule 148). A '
    'copy of the mod-boss-mechanics resolve spell (Physical).',
    icon=_ICON_SLAM,
)

slam_tank_224251 = spell(
    id=SPELL_SLAM_TANK, name='Sweeping Slam', school=School.NORMAL, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=_CAST_RANGE, duration_ms=0,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_points=0, die_sides=0,
                    implicit_target_a=TARGET_UNIT_TARGET_ENEMY, potency_excluded=_SCRIPT_BASE_POINT)],
    spell_icon_id=_ICON_SLAM,
    notes=f'{_D7}: the tank\'s own Slam as the bar lands: 40% (heroic 50%) of the tank row (RefFlatOn on the tank; '
          'heroic through Fury and Unbound), no Weakened (the tank always takes it), then the 20 yd throw straight '
          'away from him: toward the next seal when the tank stood with its back to it (live tag 1549). Cast '
          '(triggered) by him with the base point the script computes. Physical.',
    raw_overrides=kit_raw('His fists strike the one facing him.', **_SCRIPT_HIT_RAW),
)

# --- Let the Blood Flow -----------------------------------------------------------------------------------------------

bleed_224252 = spell(
    id=SPELL_BLEED, name='Let the Blood Flow', school=School.NORMAL, dispel=0, mechanic=_MECHANIC_BLEED,
    attributes=ATTR0_AURA_IS_DEBUFF, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=_CAST_RANGE, duration_ms=BLEED_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DAMAGE, base_points=0, die_sides=0,
                    amplitude=BLEED_TICK_MS, implicit_target_a=TARGET_UNIT_TARGET_ANY,
                    potency_excluded=_SCRIPT_BASE_POINT)],
    spell_icon_id=_ICON_BLEED,
    notes=f'{_D7}: at 16 s of each cycle, with the yell (group 6), on two (heroic three) random players, the tank '
          'included (rule 16; live tag 1545): 5% (heroic 6%) of the reference row every 2 s for 12 s, the tank row '
          'on the tank, set per target by the script as it lands (CastCustomSpell base point 0: RefFlatOn, grown by '
          'Unbound on normal and by Fury and Unbound on heroic). A bleed (mechanic 15: armor does not reduce it), '
          'not dispellable: the healer\'s job; always hits (R-1 GC m1: never dodged, parried or missed). '
          'V AT_REND_MARK = the shipped red State 90554 (Rend Flesh 3147\'s anim 176 is absent on TrollDire; the '
          'lasting red marker is the read).',
    raw_overrides=kit_raw('The blood flows.', aura_text('Bleeding.'), instant=True, DefenseType=_DEFENSE_MELEE,
                          SpellVisualID_1=AT_REND_MARK, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT,
                          AttributesEx3=ATTR3_ALWAYS_HIT | ATTR3_IGNORE_CASTER_MODIFIERS,
                          AttributesEx4=ATTR4_NO_CAST_LOG, AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)
