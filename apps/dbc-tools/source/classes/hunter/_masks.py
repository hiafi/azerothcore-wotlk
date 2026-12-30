"""
Hunter - named SpellFamilyFlags (SpellClassMask_{1,2,3} / EffectSpellClassMask{A,B,C}_{1,2,3})
constants, composite (d0, d1, d2) masks, plus `spell_proc` PROC_* constants, shared across the
Beast Mastery / Marksmanship / Survival rework passes and the pet kit work.

Leading underscore = not loaded as a class file by lib/dsl/registry.py's load_class_package (see
source/classes/README.md), just an importable module - `from . import _masks as m`.

Bit values below are the raw SpellFamilyFlags dword contents (the "final" masked value a row's
SpellClassMask_N / EffectSpellClassMaskX_N column carries), not bit positions. Source:
.agents/plans/hunter-rework/hunter-rework.SHARED.md A3.2 (created in H0 WP-0, append-only; a
renamed or retyped constant is a review blocker).

Never put a "poisoned" bit (SHARED A3.1) on a non-carrier, and no new reader mask may contain
d1 b28 (the pet bit).
"""

# --- d0 (SpellClassMask_1 / EffectSpellClassMaskX_1) ---
AUTO_SHOT = 0x1                      # 75, Wild Quiver Auto Shot 53254
MONGOOSE_BITE = 0x2                  # 1495 only after H0 (Raptor Strike leaves it)
EXPLOSIVE_TRAP_EFFECT = 0x4          # 13812
FREEZING_TRAP_EFFECT = 0x8           # 3355, 60210 - trap-activation key, Glyph of Freezing Trap
FROST_TRAP_AURA = 0x10               # 13810 - trap-activation key
RAPID_FIRE = 0x20                    # poisoned: spell_hun_rapid_recuperation
WING_CLIP = 0x40
TRAP = 0x80                          # every trap place spell, Freezing Arrow, Black Arrow 3674 (until S3)
FEIGN_DEATH = 0x100
CONCUSSIVE_SHOT = 0x200
HUNTERS_MARK = 0x400                 # poisoned: DR / duration / MOD_STALKED readers
ARCANE_SHOT = 0x800
MULTI_SHOT = 0x1000
VOLLEY = 0x2000
SERPENT_STING = 0x4000
SCORPID_STING = 0x8000
TRANQUILIZING_DISTRACTING = 0x10000  # 19801 + 20736 (+ pet Roar of Sacrifice 53480)
AIMED_SHOT = 0x20000                 # poisoned: load fix
SCATTER_SILENCING = 0x40000          # 19503, 37506, 34490
ASPECT_OF_THE_MONKEY = 0x80000       # aspect bit
ASPECT_OF_THE_HAWK = 0x100000        # aspect bit
ASPECT_OF_THE_CHEETAH_PACK = 0x200000  # aspect bit
EYES_OF_THE_BEAST = 0x400000
MEND_PET = 0x800000
REVIVE_PET = 0x1000000
TAMED_PET_PASSIVE_01 = 0x2000000     # .. 07 = 0x80000000 (d0 b25-b31), pet channels
TAMED_PET_PASSIVE_02 = 0x4000000     # Medicinal Sting since W8 (MEDICINAL_STING below)
TAMED_PET_PASSIVE_03 = 0x8000000
TAMED_PET_PASSIVE_04 = 0x10000000
TAMED_PET_PASSIVE_05 = 0x20000000    # backup bit; Arcane Bullet since W5 (ARCANE_BULLET below)
TAMED_PET_PASSIVE_06 = 0x40000000
TAMED_PET_PASSIVE_07 = 0x80000000    # backup bit; Burst Shot since W5 (BURST_SHOT below)

# --- d1 (SpellClassMask_2 / EffectSpellClassMaskX_2) ---
OLD_STEADY_SHOT_NEVER = 0x1          # poisoned: SpellEffects.cpp:672 hardcode, Glyph of Steady Shot
DETERRENCE = 0x2
TAMED_PET_PASSIVE_08 = 0x4           # backup bit; Locust Shot since W5 (LOCUST_SHOT below)
TAMED_PET_PASSIVE_09 = 0x8
TAMED_PET_PASSIVE_10 = 0x10          # backup bit; Blooming Shot since W8 (BLOOMING_SHOT below)
FEROCIOUS_INSPIRATION_PET = 0x20     # 75593
WILDFIRE_BOMB = 0x40                 # S3
VIPER_STING = 0x80
WYVERN_STING_DOT = 0x100             # 24131
HAWK_PROC = 0x200                    # Quick Shots 6150, rewritten in H0
FIRE_BREATH_PET = 0x400
KILL_COMMAND = 0x800
WYVERN_STING = 0x1000                # poisoned: DR, PvP duration, Noxious Stings
SNAKE_TRAP_EFFECT = 0x2000           # 45145, 57879
DISENGAGE = 0x4000
FLARE = 0x8000
SCARE_BEAST = 0x10000
DISTRACTING_SHOT = 0x20000
ASPECT_OF_THE_VIPER = 0x40000        # aspect bit
MANTIS_STRIKE = 0x80000              # S3 (Counterattack 19306 until then)
MISDIRECTION = 0x100000
TRUESHOT_AURA = 0x200000
ASPECT_OF_THE_WILD = 0x400000        # aspect bit
KILL_SHOT = 0x800000                 # poisoned: +0.4 RAP hardcode
RAPID_KILLING = 0x1000000
BESTIAL_WRATH = 0x2000000
TAR_BOMB = 0x4000000                 # S3
BURNING_TAR = 0x8000000              # S3 (Black Arrow 3674 until then)
PET_ABILITY = 0x10000000             # every pet-cast family-9 spell keeps it; never in a reader mask
PET_UTILITY = 0x20000000             # hunter-pet-families F0: every slot 2 / 3 pet utility (Mobility); was DASH_DIVE
DASH_DIVE = PET_UTILITY               # alias kept (append-only file); the retired Dive 23145 still carries it
SAVAGE_REND = 0x40000000
EXPLOSIVE_SHOT = 0x80000000          # poisoned: periodic -> 53352 hardcode

# --- d2 (SpellClassMask_3 / EffectSpellClassMaskX_3) ---
CHIMERA_SHOT = 0x1
TRACKING = 0x2
MASTERS_CALL = 0x4
INTIMIDATION = 0x8
ASPECT_OF_THE_BEAST = 0x10           # aspect bit
CLUSTER_BOMBS = 0x20                 # S3
GLAIVE_TOSS = 0x40                   # H0
WILD_QUIVER = 0x80
TRANQUILIZING_SHOT = 0x100
EXPLOSIVE_SHOT_TICK = 0x200          # 53352
CHIMERA_TRIGGERS = 0x400             # backup bit after S2
CHIMERA_SERPENT = 0x800              # 53353
ASPECT_OF_THE_DRAGONHAWK = 0x1000    # aspect bit
DRAGONHAWK_DODGE = 0x2000            # 61848 (inert after H0)
EXPLOSIVE_TRAP_EFFECT_D2 = 0x4000    # trap-activation key
SCATTER_SHOT = 0x8000
RAPTOR_STRIKE = 0x10000
IMMOLATION_TRAP_EFFECT = 0x20000     # trap-activation key
FROST_TRAP_63487 = 0x40000            # 63487's own flags are zeroed: Forbidden Technique's bit since W10
MASTERS_CALL_TRIGGERS = 0x80000
CALL_STABLED_PET = 0x100000
COMMAND_PRESS = 0x200000             # S1
COMMANDED_PET_SPELL = 0x400000       # S1, always with PET_ABILITY
PET_BASIC_ATTACK = 0x800000          # H0-P, always with PET_ABILITY
STOMP = 0x1000000                    # S1, always with PET_ABILITY
DRAGONHAWK_EXPLOSION = 0x2000000     # H0
VIPER_POISON = 0x4000000             # H0
MARK_PRESS = 0x8000000               # S2
MARK_DOT = 0x10000000                # S2
STEADY_SHOT = 0x20000000             # H0
HALF_VOLLEY = 0x40000000             # S2
GIFT_OF_THE_NAARU = 0x80000000       # racial 59543 (Readiness excludes it by id)

# --- composites (d0, d1, d2) ---
STEADY_SHOT_MASK = (0, 0, STEADY_SHOT)
THREE_STRIKES = (MONGOOSE_BITE, MANTIS_STRIKE, RAPTOR_STRIKE)
ASPECT_SPECIFIC = (0x380000, 0x440000, 0x1010)          # never on a non-aspect (SpellInfo.cpp:2207-2208)
TRAP_ACTIVATION_KEYS = (0x18, 0, 0x24000)               # + Snake Trap 57879 by id (Spell.cpp:2350-2356)
# Pet groups. *_CARRIER = what the carrier spells hold (d1 b28 + the group's d2 bit); never use one as a talent's
# EffectSpellClassMask or a spell_proc family mask, because IsAffected matches on ANY shared bit and d1 b28 would reach
# Growl, Dash, Furious Howl, every command and Stomp. Readers use *_READER (the d2 bit alone). Lint (c), §C7.6.
PET_BASIC_ATTACKS_CARRIER = (0, PET_ABILITY, PET_BASIC_ATTACK)
COMMANDED_PET_SPELLS_CARRIER = (0, PET_ABILITY, COMMANDED_PET_SPELL)
STOMP_CARRIER = (0, PET_ABILITY, STOMP)
PET_BASIC_READER = (0, 0, PET_BASIC_ATTACK)          # PET kit auras 201706-201708, BM Culling the Herd / Improved Viper
COMMANDED_READER = (0, 0, COMMANDED_PET_SPELL)       # BM Phoenix's Plume, Master's Command
STOMP_READER = (0, 0, STOMP)                         # BM Earthshaker
COMMAND_PRESS_READER = (0, 0, COMMAND_PRESS)          # BM Longevity (Command I / II cooldown)
BM_PET_PROC_MASK = (0, 0, COMMANDED_PET_SPELL | PET_BASIC_ATTACK)  # spell_proc family mask, no d1 b28 (BM 2.4)
KC_READER = (0, KILL_COMMAND, 0)                     # BM Focused Fire, Catlike Reflexes, 201812

# --- spell_proc constants (SpellMgr.h) ---
PROC_FLAG_DONE_RANGED_AUTO_ATTACK = 0x40
PROC_FLAG_DONE_SPELL_RANGED_DMG_CLASS = 0x100
PROC_FLAG_TAKEN_DAMAGE = 0x100000
PROC_FLAG_DONE_PERIODIC = 0x40000
PROC_FLAG_DONE_TRAP_ACTIVATION = 0x200000
ASPECT_PROC_FLAGS = PROC_FLAG_DONE_RANGED_AUTO_ATTACK | PROC_FLAG_DONE_SPELL_RANGED_DMG_CLASS  # 0x140
PROC_SPELL_PHASE_CAST = 0x1
PROC_SPELL_PHASE_HIT = 0x2
PROC_SPELL_PHASE_FINISH = 0x4
PROC_HIT_NORMAL = 0x1
PROC_HIT_CRITICAL = 0x2
PROC_ATTR_TRIGGERED_CAN_PROC = 0x2

# --- S2 Marksmanship composites (MARKSMANSHIP.md 2.4; appended by S2a WP-0, values in the trailing comments) ---
AIMED_SHOT_MASK = (AIMED_SHOT, 0, 0)                                          # (0x20000, 0, 0)
CHIMERA_SHOT_MASK = (0, 0, CHIMERA_SHOT)                                      # (0, 0, 0x1)
STEADY_AIMED = (AIMED_SHOT, 0, STEADY_SHOT)                                   # (0x20000, 0, 0x20000000)
# Arcane, Multi, Aimed (+ricochet/bounce), Silencing/Scatter, Kill Shot, Chimera, marks, Steady; since classless
# enchants W5 also the taught shots Arcane Bullet (d0 b29), Burst Shot (d0 b31) and Locust Shot (d1 b2), the former
# backup bits TAMED_PET_PASSIVE_05 / _07 / _08 (aliases ARCANE_BULLET, BURST_SHOT, LOCUST_SHOT at the end of the file);
# since W8 also Blooming Shot (d1 b4, TAMED_PET_PASSIVE_10); since W10 Forbidden Technique (d2 b18, FROST_TRAP_63487)
HUNTER_SHOTS = (
    ARCANE_SHOT | MULTI_SHOT | AIMED_SHOT | SCATTER_SILENCING | TAMED_PET_PASSIVE_05 | TAMED_PET_PASSIVE_07,
    KILL_SHOT | TAMED_PET_PASSIVE_08 | TAMED_PET_PASSIVE_10,
    CHIMERA_SHOT | MARK_PRESS | STEADY_SHOT | FROST_TRAP_63487,
)                                                                             # (0xA0061800, 0x800014, 0x28040001)
RWS_SHOTS = (HUNTER_SHOTS[0] | AUTO_SHOT, HUNTER_SHOTS[1], HUNTER_SHOTS[2])  # (0xA0061801, 0x800014, 0x28040001)
# HUNTER_SHOTS + Volley tick, Explosive Shot + tick, Glaive Toss, Chimera - Serpent, half Volley, mark DoTs
MORTAL_SHOTS_MASK = (
    HUNTER_SHOTS[0] | VOLLEY,
    HUNTER_SHOTS[1] | EXPLOSIVE_SHOT,
    HUNTER_SHOTS[2] | EXPLOSIVE_SHOT_TICK | GLAIVE_TOSS | CHIMERA_SERPENT | HALF_VOLLEY | MARK_DOT,
)                                                                             # (0xA0063800, 0x80800014, 0x78040A41)
RAPID_KILLING_BUFF = (AIMED_SHOT | ARCANE_SHOT, KILL_SHOT, CHIMERA_SHOT)      # (0x20800, 0x800000, 0x1)
IMPROVED_STINGS_MASK = (SERPENT_STING, 0, MARK_DOT)                           # (0x4000, 0, 0x10000000)
VOLLEY_DAMAGE = (VOLLEY, 0, HALF_VOLLEY)                                      # (0x2000, 0, 0x40000000)
BARRAGE_DAMAGE = (VOLLEY | MULTI_SHOT, 0, HALF_VOLLEY)                        # (0x3000, 0, 0x40000000)
WILD_QUIVER_PROC = (AUTO_SHOT, 0, STEADY_SHOT)                                # (0x1, 0, 0x20000000)

# --- S3 Survival composites (SURVIVAL.md 2.5; appended by S3a WP-0 0-dsl, tuples are (d0, d1, d2)) ---
STRIKE_HITS = (MONGOOSE_BITE, MANTIS_STRIKE, 0)                                  # Deadly Focus %, Predator's Guard / Scavenger triggers
RELENTLESS_PROC = (0, MANTIS_STRIKE, RAPTOR_STRIKE)                              # Mongoose Fury trigger
KILLER_INSTINCT_PROC = (MONGOOSE_BITE, EXPLOSIVE_SHOT, GLAIVE_TOSS)              # Mantis enable trigger
SV_TNT_DAMAGE = (
    EXPLOSIVE_TRAP_EFFECT,
    EXPLOSIVE_SHOT | WILDFIRE_BOMB | TAR_BOMB,
    EXPLOSIVE_SHOT_TICK | CLUSTER_BOMBS,
)                                                                                # T.N.T. %, Mastery (direct)
SV_TNT_DOT = (EXPLOSIVE_TRAP_EFFECT, WILDFIRE_BOMB | BURNING_TAR, IMMOLATION_TRAP_EFFECT)   # T.N.T. % (periodic)
SV_MASTERY_DOT = (EXPLOSIVE_TRAP_EFFECT, WILDFIRE_BOMB | BURNING_TAR, 0)         # Mastery (periodic; no Immolation)
DEMOLITIONS_DAMAGE = (0, WILDFIRE_BOMB | EXPLOSIVE_SHOT, EXPLOSIVE_SHOT_TICK)
DEMOLITIONS_DOT = (0, WILDFIRE_BOMB, 0)
TRAP_MASTERY_DOT = (EXPLOSIVE_TRAP_EFFECT, 0, IMMOLATION_TRAP_EFFECT)
SURVIVAL_INSTINCTS_CRIT = (
    ARCANE_SHOT,
    EXPLOSIVE_SHOT | WILDFIRE_BOMB,
    STEADY_SHOT | EXPLOSIVE_SHOT_TICK | GLAIVE_TOSS,
)
RESOURCEFULNESS_COST = (TRAP | MONGOOSE_BITE, MANTIS_STRIKE, RAPTOR_STRIKE)
HUNTING_PARTY_PROC = (
    ARCANE_SHOT | MONGOOSE_BITE,
    EXPLOSIVE_SHOT | MANTIS_STRIKE,
    STEADY_SHOT | RAPTOR_STRIKE | GLAIVE_TOSS,
)
THRILL_PROC = (
    ARCANE_SHOT | MULTI_SHOT | AIMED_SHOT | SCATTER_SILENCING,
    KILL_SHOT | EXPLOSIVE_SHOT,
    STEADY_SHOT | CHIMERA_SHOT | MARK_PRESS,
)
LOCK_AND_LOAD_PROC = (
    FREEZING_TRAP_EFFECT | FROST_TRAP_AURA,
    BURNING_TAR,
    EXPLOSIVE_TRAP_EFFECT_D2 | IMMOLATION_TRAP_EFFECT,
)                                                                                # = live row masks (0x18, 0x8000000, 0x24000)
PONE_ALL_EXCEPT_BURNING_TAR = (0xFFFFFFFF, 0xFFFFFFFF & ~(BURNING_TAR | PET_ABILITY), 0xFFFFFFFF)  # 271 reader only
GLYPH_EXPLOSIVE_SHOT = (0, EXPLOSIVE_SHOT, EXPLOSIVE_SHOT_TICK)
TAMED_PET_PASSIVE_01_MASK = (TAMED_PET_PASSIVE_01, 0, 0)                         # HvW pet damage (Unleashed Fury's channel)

# --- hunter-pet-families F0 (PLAN §5.3, CORE-AUDIT §5): the pet utility group on d1 b29 ---
# Carrier: every slot 2 / slot 3 utility (d1 b28 pet ability + d1 b29 pet utility). Reader: Mobility 53483 / 53485
# (d1 b29 alone; lint (c) keeps d1 b28 out of every reader). The raid cooldowns Ancient Hysteria, Eternal Guardian and
# Earthen Bulwark carry PET_ABILITY only (ruling 10: Mobility does not reach them).
PET_UTILITY_CARRIER = (0, PET_ABILITY | PET_UTILITY, 0)
PET_UTILITY_READER = (0, PET_UTILITY, 0)

# --- gear-scaling GS5 P2 (2026-11-29): the Aspect of the Beast pet buff 201603 on d2 b10 ---
# d2 b10 was CHIMERA_TRIGGERS, a backup bit since S2a stripped it from Chimera Shot - Serpent 53353. Its only other
# carriers are the stock Chimera Shot - Viper / Scorpid / Wyvern 53358 / 53359 / 53366, which nothing casts (the stock
# spell_hun_chimera_shot is unbound from 53209). Reader: Improved Aspect of the Beast eff1 (the buff's EFFECT1 bonus).
# Never an aspect bit (ASPECT_SPECIFIC): 201603 must not count as an aspect.
BEAST_PET_BUFF = CHIMERA_TRIGGERS                                                # d2 0x400
BEAST_PET_BUFF_READER = (0, 0, BEAST_PET_BUFF)

# --- classless enchants W5 (census-w5/CENSUS-W5-D.md 1.3): three backup bits become taught hunter shots ---
# The carriers' own flags are zeroed (Tamed Pet Passive 05 19589, 07 20784, 08 34666 in source/spells/npc.csv; their
# only readers were retired talents), so no other spell carries these bits. Each is in HUNTER_SHOTS (so RWS_SHOTS,
# MORTAL_SHOTS_MASK, the Sniper Training buffs and the C++ Hunter IsHunterShot follow) and in no proc composite (Thrill
# of the Hunt, Hunting Party, Wild Quiver, Lock and Load) nor STEADY_SHOT_MASK (Cobra Strikes, Master Marksman, ...).
# TAMED_PET_PASSIVE_10 (d1 b4) was the last backup bit until W8 (below); d2 b10 is BEAST_PET_BUFF.
ARCANE_BULLET = TAMED_PET_PASSIVE_05                                             # d0 0x20000000, enchant 58
BURST_SHOT = TAMED_PET_PASSIVE_07                                                # d0 0x80000000, enchant 59
LOCUST_SHOT = TAMED_PET_PASSIVE_08                                               # d1 0x4, enchant 61
ARCANE_BULLET_MASK = (ARCANE_BULLET, 0, 0)
BURST_SHOT_MASK = (BURST_SHOT, 0, 0)
LOCUST_SHOT_MASK = (0, LOCUST_SHOT, 0)
W5_SHOTS = (ARCANE_BULLET | BURST_SHOT, LOCUST_SHOT, 0)                          # (0xA0000000, 0x4, 0)

# --- classless enchants W8 (census-w8/CENSUS-W8-B.md, WP5-REPORT.md): Grove Ranger's two taught shots, enchant 82 ---
# The carriers' own flags are zeroed (the hidden pet passives 34675 and 19580 in source/spells/npc.csv; their only
# readers are retired talents), so no other spell carries these bits. Blooming Shot is in HUNTER_SHOTS, as the W5 shots
# are. Medicinal Sting is in no composite: it is no Serpent Sting and no shot. No backup bit is left.
BLOOMING_SHOT = TAMED_PET_PASSIVE_10                                             # d1 0x10
MEDICINAL_STING = TAMED_PET_PASSIVE_02                                           # d0 0x4000000
BLOOMING_SHOT_MASK = (0, BLOOMING_SHOT, 0)
MEDICINAL_STING_MASK = (MEDICINAL_STING, 0, 0)

# --- classless enchants W10 (census-w10/CENSUS-W10-F.md 3, WP2-REPORT.md): Forbidden Technique's shot, enchant 94 ---
# d2 b18 was carried by 63487 alone, the spell the Frost Trap object casts (no damage: it only triggers 67035 and
# 13810); its flags are zeroed in source/spells/npc.csv. Its only reader was Point of No Escape 202058 (every bit). It
# is outside the trap activation keys (d2 0x24000) and no spell_proc row of family 9 holds it. In HUNTER_SHOTS, as the
# W5 shots are.
FORBIDDEN_TECHNIQUE = FROST_TRAP_63487                                           # d2 0x40000
FORBIDDEN_TECHNIQUE_MASK = (0, 0, FORBIDDEN_TECHNIQUE)
