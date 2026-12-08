"""
Dire Maul build, WP V: the visual ids the fifteen boss files use, one place (not loaded on its own: the leading
underscore keeps the package loader from treating it as a declaration file; boss files import it with
`from ._visuals import ...`, like `_common.py` and zul_gurub/_visuals.py). A boss WP asks for a change in its report;
nobody else edits this file.

Source: .agents/plans/dire-maul-build/dire-maul-build.VISUALS-REPORT.md (Part 1 per boss, Part 2 new rows, the per-boss
id list) and handoff s3.10 with the user ruling of s10 (s7 #32 A: V extracts the two required Ascension models, the
bloodsplat pool and the water tornado, and mints rows 94000-94021; the optional wave, geyser and eight Raid_UI_FX
files ride along because they came cheaply; the three Guards keep their shared stock look CDI 11561).
Ids, kits, mesh bounds and textures were read, nothing was rendered, so every look is unconfirmed until seen in game.

Five kinds of constant:

- MINTED (client patch-M, by apps/dbc-tools/patch_dire_maul_vfx_models.py): `SV_*` (94000-94021), `DISPLAY_BLOOD_POOL`
  (90980) and `GODI_OGRE_POST` / `GODI_GROUND_RUBBLE` (90035 / 90036). They must equal the patch script's constants
  (lib/test_dire_maul_vfx.py pins it), all inside the reserved blocks of ids.yaml `dire_maul`. Every minted row has an
  `*_ALT` fallback (the stock or shipped look; the pool and the spout also have the BM marker as a fallback).
- SHIPPED (already in patch-M or the working copy: earlier builds): nothing ships for them. Names start with
  `SHIPPED_`.
- STOCK: ids that already exist in the 3.3.5 client. Nothing ships and no id is minted.
- TELEGRAPH MARKERS (kit displays 91000-93999: the BM cones, discs, rings, lines) are not named here: the boss files use
  the mod-boss-mechanics registry kinds and `Color(...)`, never a display id. The color words are in "Colors" below.
- BOSS-CODE names (the spec's mechanic id prefixes): ZT Zevrim, HS Hydrospawn, LT Lethtendris, AZ Alzzin, TW Tendris,
  IR Illyanna, MK Kalendris, PT the Prince, IM Immol'thar, GM Mol'dar, SK Kreeg, GF Fengus, GS Slip'kik, CK Kromcrush,
  KG King Gordok, HM Gordok's hard mode (Da Court).

Prefixes tell the table of an id: `SV_` / `SHIPPED_` / `<boss code>_` are SpellVisual ids, `DISPLAY_` creature displays,
`GODI_` gameobject displays, `ITEM_` and `CREATURE_` neither. Floats are scales and never ids. `*_ALT` / `*_ALT_2` are
the VR alternates (one-constant swaps if the playtest rejects the pick).

Looks that must NOT be wired (handoff s3.10 "never wired", VR flags; the test pins them): SV 8331 as a lasting spout
(once at the erupt is fine, `HS_SPOUT_ERUPT`), SV 36 for Void Arc, SV 262 for Arcane Missiles, SV 38 as the tendril, SV
8629 as Corruption, SV 8372 as Fel Seep, SV 7597 as Bonds, SV 8722 / 8721 as the blade enchants, SV 7434 as the gaze;
also SV 6665 and the War Stomp 4304 / 2355 (a stun pose, anim 14), SV 672 for a Trample (a taunt glyph), SV 227 for a
whirl (no spin).

SCALES (read before wiring a display): `Unit::SetDisplayId(id, scale)` sets the OBJECT scale and the client multiplies
it by the display row's own CreatureModelScale. `creature_model_info` radius and reach (patch SQL) are the values AT
OBJECT SCALE 1 and the core multiplies them by the object scale. The blood pool takes `pool_scale(radius)`.
"""

# --- Colors -----------------------------------------------------------------------------------------------------------

# BM marker colors (mod-boss-mechanics README "Colors"). The East and West wing floors and the Gordok hall tone are
# unmeasured; additive markers can wash out on bright floors (VR), so the playtest confirms these.
MARKER_DEFAULT = "red"                  # damage circles, lanes, cones
MARKER_GET_IN = "blue"                  # soaks, safe spots
MARKER_WATER = "blue"                   # Hydrospawn's spouts and floods
MARKER_CHALLENGE_RING = "white"         # King Gordok's 35 yd stay-inside ring (HM_CIRCLE)
MARKER_TRIPWIRE = "white"               # Slip'kik's tripwires
BM_COLORS = ("red", "yellow", "blue", "purple", "orange", "green", "teal", "white", "black")

# --- Minted (patch-M) -------------------------------------------------------------------------------------------------

# SpellVisual ids. The patch script has the rows.
SV_WATERSPOUT = 94000           # State on the base: Ascension water tornado at 1.2 (HS2 spout)
SV_FLOOD_WAVE = 94001           # State on a stalker's base: Ascension water wave at 1.5 (HS1, optional)
SV_GEYSER = 94002               # InstantAreaKit: Ascension geyser impact at 0.45 (HS3, optional)
SV_FLAME_SWEEP = 94003          # CastKit on the Breath: stock dragonflamebreath180 at 0.15 after Fire Precast (PT2)
SV_FIRE_BREATH_CONE = 94004     # CastKit on the Breath: the narrow stock dragonflamebreath at 0.12 (SK4 lit Spit)
SV_VINE_BOND = 94005            # copy row: StateKit 79 only, a green vine beam (AZ17)
SV_TENDRIL = 94006              # copy row: ChannelKit 12262 only, a thick green vine beam (AZ2)
SV_CORRUPTION = 94007           # copy row: StateKit 234 only, Corruption's shadow dots (AZ11)
SV_DRUNK = 94008                # copy of kit 691: the befuddle head effect without anim 14 (SK2)
SV_BOOZE_SPIT = 94009           # SV 6665's cast and impact without its State (SK4)
SV_CONCUSSIVE = 94010           # SV 3180's missile and impact without Sap_State_Head (IR5)
SV_TRAP_PARTS = 94011           # State kit: the stock wrench in the right hand (GS7)
SV_DREAM_BLOOM = 94012          # State on the base: stock Tranquility Area at 0.33, about 6 yd (AZ15)
SV_CHAIN_HEAT = 94013           # the Scourge Hook channel with chain effect 344, a red beam (IM2)
SV_ORDER_X = 94014              # State on the base: Raid_UI_FX_Red, the X sign (CK3 to CK5, HM14)
SV_ORDER_STAR = 94015           # Yellow, star
SV_ORDER_SQUARE = 94016         # Cyan, square
SV_ORDER_TRIANGLE = 94017       # Green, triangle
SV_ORDER_DIAMOND = 94018        # Purple, diamond
SV_ORDER_CIRCLE = 94019         # Orange, circle
SV_ORDER_MOON = 94020           # Silver, moon
SV_ORDER_SKULL = 94021          # White, skull
MINTED_SPELL_VISUALS = tuple(range(94000, 94022))
SV_ORDER_SIGNS = (SV_ORDER_X, SV_ORDER_STAR, SV_ORDER_SQUARE, SV_ORDER_TRIANGLE, SV_ORDER_DIAMOND, SV_ORDER_CIRCLE,
                  SV_ORDER_MOON, SV_ORDER_SKULL)

# Creature display (CreatureModelData = CreatureDisplayInfo number).
DISPLAY_BLOOD_POOL = 90980      # the Ascension bloodsplat quad (14.3 yd across), flat: scale = pool_scale(radius) (D1)
MINTED_CREATURE_DISPLAYS = (DISPLAY_BLOOD_POOL,)
# Game object displays (stock models, no vmap collision: a pillar that must block line of sight uses 7787 or 205).
GODI_OGRE_POST = 90035          # DiremaulOgrePost03 (6.9 x 7.5 x 9.7 yd): Mol'dar's pillar, optional
GODI_GROUND_RUBBLE = 90036      # DiremaulGroundRubble02 (3.3 x 2.7 x 0.7 yd): Mol'dar's rubble, optional
MINTED_GAMEOBJECT_DISPLAYS = (GODI_OGRE_POST, GODI_GROUND_RUBBLE)

# Their fallbacks (what a boss uses if the playtest rejects the minted look).
SV_WATERSPOUT_FALLBACK = 8331           # one-shot splash only; the lasting look is then a BM blue circle
SV_FLOOD_WAVE_FALLBACK = 6779
SV_GEYSER_FALLBACK = 6501
SV_FLAME_SWEEP_FALLBACK = 90802                    # a red hand glow; the BM Frontal marker is the shape
SV_FIRE_BREATH_CONE_FALLBACK = 90802
SV_VINE_BOND_FALLBACK = 14876
SV_TENDRIL_FALLBACK = 9920
SV_CORRUPTION_FALLBACK = 90506
SV_DRUNK_FALLBACK = 90506
SV_BOOZE_SPIT_FALLBACK = 1463            # a burst on the target (SK_RUM); SV 6665 itself is never wired
SV_CONCUSSIVE_FALLBACK = 90506
SV_TRAP_PARTS_FALLBACK = 90603
SV_DREAM_BLOOM_FALLBACK = None          # the shipped nature disc DISPLAY_DREAM_DISC (CDI 90850) is the fallback
SV_CHAIN_HEAT_FALLBACK = 12814
SV_ORDER_FALLBACK = 3239                # the three Zul'Gurub cat marks 90903 to 90905 plus this white one
DISPLAY_BLOOD_POOL_FALLBACK = None      # no stock look: a BM red circle (the pool is the circle)
GODI_OGRE_POST_FALLBACK = 7787
GODI_GROUND_RUBBLE_FALLBACK = 6926

# Scale hints set on the creature or object, not in the DBC (floats on purpose: not ids).
BLOOD_POOL_QUAD_RADIUS = 6.5            # VR: object scale = radius / 6.5; grows 0.75 yd per second via SetObjectScale
DISC_QUAD_RADIUS = 4.8                  # the family discs (CDI 90850 and the school discs) are 9.6 yd quads
WEB_SIZE = 0.35                         # GODI 6688, Lethtendris's web (a 6.5 x 11 yd wall)
MUG_SIZE = 3.0                          # GODI 6153, Kreeg's mug (about 2.2 yd)
WATERSPOUT_SCALE = 1.2                  # information: the patch script's own SVEN scale
FLAME_SWEEP_SCALE = 0.15
FLAME_SWEEP_RADIUS_YARDS = 10.0         # information: the spec's 10 yd; playtest confirms the 0.15 scale


def pool_scale(radius_yards: float) -> float:
    """Object scale of the blood pool display for a radius in yards."""
    return radius_yards / BLOOD_POOL_QUAD_RADIUS


def disc_scale(radius_yards: float) -> float:
    """Object scale of a family disc (CDI 90850 and the school discs) for a radius in yards."""
    return radius_yards / DISC_QUAD_RADIUS


# creature_model_info the patch SQL sets (radius, reach), AT OBJECT SCALE 1.
MODEL_INFO_BLOOD_POOL = (0.5, 0.5)      # a flat model: melee must not see it

# --- Shipped (patch-M and the working copy) ---------------------------------------------------------------------------

SHIPPED_RED_AURA = 90554                # Scarlet Monastery / Ragefire red State on the body (Bloodfed, Temper, Anger)
SHIPPED_KEENED_SKULL = 90506            # Stratholme head State (a debuff mark; the generic fallback)
SHIPPED_FEL_RIFT_GROUND = 90855         # world bosses' fel ground State (Fel Seep, the ripe pod)
SHIPPED_FEL_SPOT = 90371                # Ragefire's fel spot (the active pod, the Fel Meteor alternate)
SHIPPED_LIQUID_FIRE_6 = 90900           # Zul'Gurub's 6 yd lasting fire patch (the Firewater, Burning Path)
SHIPPED_CAT_MARK_RED = 90903            # Zul'Gurub cat marks: red over the head
SHIPPED_CAT_MARK_BLUE = 90904
SHIPPED_CAT_MARK_GREEN = 90905
SHIPPED_SHAFT_GLOW_BLUE = 90800         # Uldaman blade glows
SHIPPED_SHAFT_GLOW_GOLD = 90801
SHIPPED_SHAFT_GLOW_RED = 90802
SHIPPED_INFUSION_GLOW_ARCANE = 90804
SHIPPED_WILD_BOLT_ARCANE = 90805        # Uldaman arcane bolt (the Arcane Missiles alternate)
SHIPPED_FROST_GLOW = 90850              # world bosses' frost blade glow (a SpellVisual; CDI 90850 is the nature disc)
SHIPPED_ALARM_PULSE = 90753             # Gnomeregan ThunderClap burst (the stomp ring alternate)
SHIPPED_SPLINTER = 90344                # Deadmines splinter burst (Tendris's bed)
SHIPPED_WEB_PATCH = 90659               # Blackrock Depths web patch (Lethtendris's floor)
SHIPPED_TORCH_HELD = 90603              # Blackrock Spire held torch (the trap parts alternate)
# Shipped creature displays: the projected discs and the Uldaman totems.
SHIPPED_NATURE_DISC_DISPLAY = 90850     # Gnomeregan nature disc (Alzzin's Dream disc, Kreeg's green mug disc)
SHIPPED_HOLY_DISC_DISPLAY = 90870       # Uldaman discs
SHIPPED_EARTH_DISC_DISPLAY = 90872
SHIPPED_FIRE_DISC_DISPLAY = 90874
SHIPPED_VOID_DISC_DISPLAY = 90927       # Zul'Gurub void disc
SHIPPED_TOTEM_WINDFURY_DISPLAY = 90879  # the King's totem (Cho'Rush's)
SHIPPED_TOTEM_STONESKIN_DISPLAY = 90878
SHIPPED_TOTEM_HEALING_DISPLAY = 90880
SHIPPED_TOTEM_MAGMA_DISPLAY = 90881

SHIPPED_SPELL_VISUALS = (
    SHIPPED_RED_AURA, SHIPPED_KEENED_SKULL, SHIPPED_FEL_RIFT_GROUND, SHIPPED_FEL_SPOT, SHIPPED_LIQUID_FIRE_6,
    SHIPPED_CAT_MARK_RED, SHIPPED_CAT_MARK_BLUE, SHIPPED_CAT_MARK_GREEN, SHIPPED_SHAFT_GLOW_BLUE,
    SHIPPED_SHAFT_GLOW_GOLD, SHIPPED_SHAFT_GLOW_RED, SHIPPED_INFUSION_GLOW_ARCANE, SHIPPED_WILD_BOLT_ARCANE,
    SHIPPED_FROST_GLOW, SHIPPED_ALARM_PULSE, SHIPPED_SPLINTER, SHIPPED_WEB_PATCH, SHIPPED_TORCH_HELD,
)
SHIPPED_CREATURE_DISPLAYS = (
    SHIPPED_NATURE_DISC_DISPLAY, SHIPPED_HOLY_DISC_DISPLAY, SHIPPED_EARTH_DISC_DISPLAY, SHIPPED_FIRE_DISC_DISPLAY,
    SHIPPED_VOID_DISC_DISPLAY, SHIPPED_TOTEM_WINDFURY_DISPLAY, SHIPPED_TOTEM_STONESKIN_DISPLAY,
    SHIPPED_TOTEM_HEALING_DISPLAY, SHIPPED_TOTEM_MAGMA_DISPLAY,
)

# The invisible stalker skin every kit helper wears (CDI 11686; zul_gurub/_visuals.py and every earlier build).
DISPLAY_INVISIBLE_STALKER = 11686

# ===== D1 Zevrim Thornhoof (ZT) =====

DISPLAY_ZEVRIM = 11335                  # Satyr crimson x2 (no 107 / 108 anims; cast poses 51 to 55)
DISPLAY_THORN_BINDINGS = 28634          # Ulduar Iron Roots (0.47 x 6.0 x 5.2 yd): the Thorn Bindings object
ZT_CAST = 6519
ZT_PULL = 263
ZT_PULL_ALT = 12500
ZT_ROOT = 38                            # Entangling Roots' ground State (a root pile, as the roots only)
ZT_LEECH = 12655
ZT_LEECH_ALT = 12657
ZT_KNIFE = 121
ZT_BLOODFED = SHIPPED_RED_AURA
ZT_LANE = 11766                         # a burst; the lane is the BM line
ZT_BARK = 6662
ZT_PAIN = 6519
ZT_PAIN_ALT = SV_CORRUPTION

# ===== D2 Hydrospawn (HS) =====

DISPLAY_HYDROSPAWN = 5489               # WaterElemental x1.75 (anims 41, 42, 51, 53)
DISPLAY_HYDROLING = 5561
HS_FLOOD_CAST = 6779
HS_FLOOD_CAST_ALT = 6501
HS_FLOOD_WAVE = SV_FLOOD_WAVE
HS_FLOOD_WAVE_ALT = 6779
HS_SPOUT = SV_WATERSPOUT                # the lasting spout seat; fallback a BM blue circle plus HS_SPOUT_ERUPT
HS_SPOUT_ERUPT = 8331                   # a one-shot splash: fine once at the erupt, never as a lasting look
HS_SPOUT_ALT = HS_SPOUT_ERUPT
HS_GEYSER = 6501
HS_GEYSER_ALT = SV_GEYSER
HS_RIPTIDE = 5939
HS_SUBMERSION = 6499
HS_BOLT = 7774
HS_DRINK = 6499

# ===== D3 Lethtendris + Pimgib (LT) =====

DISPLAY_LETHTENDRIS = 21012             # BloodElfFemale x1.2, extra 14342
DISPLAY_PIMGIB = 14380                  # Imp jade x1.3
GODI_WEB = 6688                         # at WEB_SIZE
LT_WEB_FLOOR = SHIPPED_WEB_PATCH
LT_FLOW = 12657
LT_FLOW_ALT = 12656
LT_GORGED = 4056                        # a State
LT_VOID_BOLT = 758
LT_VOID_ARC = 8990
LT_VOID_ARC_ALT = 9296
LT_SUMMON = 12200                       # the summon effect (D3 request; not wired yet)
LT_VOLLEY = 2318
LT_BLAST = 965
LT_BLAST_ALT = 11220                    # the BM circle is the telegraph
LT_WITHDRAWAL = SHIPPED_KEENED_SKULL
LT_MISSILES = 271
LT_MISSILES_ALT = SHIPPED_WILD_BOLT_ARCANE
LT_STARVED = 870

# ===== D4 / D4H Alzzin the Wildshaper (AZ) =====

DISPLAY_ALZZIN = 14416                  # Satyr green x2.5
DISPLAY_WOLF = 20180                    # DireWolf x2 (creature 4274's display; no cast poses in wolf form)
DISPLAY_TREE = 13173                    # Ent diseased x2.25 (creature 11461's display)
DISPLAY_NODE = 14214                    # Lasher: a Node cannot cast
DISPLAY_NODE_ALT = 12962
DISPLAY_NODE_ALT_2 = 13109
DISPLAY_MINION = 911
DISPLAY_HEIR = 12334
DISPLAY_HEIR_ALT = 21122
DISPLAY_TURNED = 11345                  # creature 11451's display: the Wildspawn Satyr a Turned player wears
DISPLAY_DREAM_DISC = SHIPPED_NATURE_DISC_DISPLAY    # the Dream disc: disc_scale(radius) on a stalker
CREATURE_FENRUS = 4274                  # creature entries of the transform auras (Dire Wolf Form 22660)
CREATURE_WARPWOOD_GUARDIAN = 11461      # Tree Form 22688
CREATURE_TURNED = 11451
GODI_VINE = 5691                        # Corrupted Crystal Vine
GODI_SHARD = 5746                       # Corrupted Crystal Shard (also Immol'thar's pylon shard)
GODI_POD = 391                          # the Warpwood Pod (G_PulsatingPlant, 4.8 yd)
AZ_SHIFT = 653                          # the visual of both Dire Wolf Form and Tree Form; the model swap is the cue
AZ_WITHER = 139
AZ_ENERVATE = 19
AZ_ENERVATE_ALT = 12657
AZ_MANGLE = 372
AZ_ROOT_HEAL = 32
AZ_ROOTS = 38
AZ_TENDRIL = SV_TENDRIL
AZ_TENDRIL_ALT = 9920
AZ_BOND = SV_VINE_BOND
AZ_BOND_ALT = 14876
AZ_CORRUPTION = SV_CORRUPTION
AZ_CORRUPTION_ALT = SHIPPED_KEENED_SKULL
AZ_FEL_SEEP = SHIPPED_FEL_RIFT_GROUND
AZ_FEL_SEEP_ALT = SHIPPED_LIQUID_FIRE_6
AZ_GIFT = 7481
AZ_DREAM = SV_DREAM_BLOOM               # the SpellVisual alternative to the disc display
AZ_METEOR = 7479
AZ_METEOR_ALT = SHIPPED_FEL_SPOT
AZ_POD_RIPE = SHIPPED_FEL_RIFT_GROUND
AZ_POD_ACTIVE = SHIPPED_FEL_SPOT
AZ_MARK = SHIPPED_CAT_MARK_RED

# ===== D5 Tendris Warpwood (TW) =====

DISPLAY_TENDRIS = 14383                 # AncientofWar diseased x2 (no cast poses 51 to 55)
DISPLAY_SAPLING = 9590                  # grows by scale
DISPLAY_PROTECTOR = 13489
GODI_SEED = 7918
GODI_SEED_ALT = 3255
TW_BED = SHIPPED_SPLINTER
TW_TRAMPLE = 8083                       # the stomp ring (never SV 672, a taunt glyph)
TW_TRAMPLE_ALT = SHIPPED_ALARM_PULSE
TW_VINES = 838
TW_ENTANGLE = 38

# ===== D6 Illyanna Ravenoak + Ferra (IR) =====

DISPLAY_ILLYANNA = 11270                # NightElfFemale x1.2, extra 8028
DISPLAY_FERRA = 1083                    # Bear diseased x1.5 (anims 14, 55, 118, 176 to 179)
GODI_TRAP_FIRE = 3074                   # the stock hunter trap family (immolation)
GODI_TRAP_ICE = 3073                    # frost trap (the Fixed Trap 179512 is already 3073)
GODI_TRAP_ICE_ALT = 3071
GODI_TRAP_EXPLOSIVE = 7121
IR_THROW = 3302                         # a cast pose only (anim 75)
IR_FIRE_BURST = 4500
IR_ICE_BURST = 4499
IR_EXPLOSION = 1463
IR_SHOT = SV_CONCUSSIVE
IR_SHOT_ALT = SHIPPED_KEENED_SKULL
IR_CHARGE = 867
IR_CHARGE_ALT = 4259
IR_MAUL = 166
IR_VOLLEY = 10384
IR_MULTI = 567
IR_GRIEF = 7278
IR_RAISE = 344

# ===== D7 Magister Kalendris (MK) =====

DISPLAY_KALENDRIS = 14384               # NightElfMale x1.2, alpha 128 (half transparent; the Shade shares it)
MK_SHADOWFORM = 3619
MK_PAIN = 71
MK_BLAST = 3057
MK_MEND = 57
MK_FLAY = 277
MK_CHANNEL = 5981
MK_DISPEL = 4343
MK_TRADE = 263

# ===== D8 Prince Tortheldrin (PT) =====

DISPLAY_PRINCE = 11256                  # NightElfMale x1 (a Breath attachment 17)
PT_FIRE = SHIPPED_SHAFT_GLOW_RED
PT_FROST = SHIPPED_FROST_GLOW
PT_ARCANE = SHIPPED_INFUSION_GLOW_ARCANE
PT_ARCANE_ALT = SHIPPED_SHAFT_GLOW_BLUE
PT_BORROWED = 4370
PT_SWEEP = SV_FLAME_SWEEP
PT_SWEEP_ALT = SHIPPED_SHAFT_GLOW_RED   # with a BM Frontal marker
PT_LANCE = 7906
PT_BLINK = 263
PT_WHIRL = 8377                         # the Whirlwind_State_Base spin (never SV 227)
PT_STREAM = 12657
PT_STREAM_ALT = 12656
PT_STOLEN = SHIPPED_INFUSION_GLOW_ARCANE
PT_OVERCHARGED = 4370
PT_STARVED = SHIPPED_KEENED_SKULL
PT_COUNTER = 239

# ===== D9 / D9H Immol'thar (IM) =====

DISPLAY_IMMOLTHAR = 14173               # VoidTerror black x3 (about 22 x 15.5 x 15 yd; anims 51 to 54, 118)
DISPLAY_EYE = 14430                     # Eye of Kilrogg x2 (attachments unknown)
DISPLAY_SUMMONER = 11207                # the four Summoners 11207 to 11210
DISPLAY_SUMMONER_2 = 11208
DISPLAY_SUMMONER_3 = 11209
DISPLAY_SUMMONER_4 = 11210
GODI_PYLON = 4714                       # the stock Crystal Generator (anims 0, 147, 148, 149)
GODI_LIMITER = 2650
GODI_LIMITER_ALT = 7214
IM_CHAIN = 12814
IM_CHAIN_ALT = 10175
IM_CHAIN_HEAT = SV_CHAIN_HEAT
IM_CHAIN_HEAT_ALT = 12814
IM_SNAP = 8097
IM_SNAP_2 = 8083
IM_GAZE = 10902                         # Eye Beam 49544's beam (never SV 7434)
IM_GAZE_ALT = 12657
IM_PORTAL = 681
IM_TRAMPLE = 8083
IM_BITE = 717
IM_FRENZY = 870
IM_PULSE = SHIPPED_ALARM_PULSE

# ===== D10 Guard Mol'dar (GM) =====

DISPLAY_MOLDAR = 11561                  # OgreWarlord gray x2.35, shared by the three Guards (ruling #32 A)
DISPLAY_MOLDAR_ALT = 14424              # OgreWarlordSkinBlack x2.35 (not built, #32 C)
ITEM_SHIELD_INTACT = 1985               # item ids of the off-hand shield swap (not visual ids)
ITEM_SHIELD_CRACKED = 2052
GODI_PILLAR = 7787                      # ID_Pillar 3.4 x 3.8 x 8.8 yd: has vmap collision, blocks sight
GODI_PILLAR_ALT = 205
GODI_PILLAR_ALT_2 = GODI_OGRE_POST      # no vmap collision
GODI_RUBBLE = 6926
GODI_RUBBLE_ALT = GODI_GROUND_RUBBLE
GODI_DOOR = 4653                        # the stock ogre door slab (the planted Door)
GM_CHARGE = 4259
GM_MARK = SHIPPED_CAT_MARK_BLUE
GM_BASH = 42
GM_MOXIE = 6682
GM_BREAK = 870
GM_BREAK_2 = 32
GM_KNEE = 6859
GM_PILLAR_HIT = 8083
GM_PILLAR_HIT_2 = 8097

# ===== D11 Stomper Kreeg (SK) =====

DISPLAY_KREEG = 11545                   # Ogre beige x2.05
GODI_MUG = 6153                         # at MUG_SIZE
DISPLAY_MUG_DISC_GREEN = SHIPPED_NATURE_DISC_DISPLAY        # the five mug school discs: disc_scale(radius)
DISPLAY_MUG_DISC_EARTH = SHIPPED_EARTH_DISC_DISPLAY
DISPLAY_MUG_DISC_HOLY = SHIPPED_HOLY_DISC_DISPLAY
DISPLAY_MUG_DISC_FIRE = SHIPPED_FIRE_DISC_DISPLAY
DISPLAY_MUG_DISC_VOID = SHIPPED_VOID_DISC_DISPLAY
SK_STOMP = 8083
SK_SPIT = SV_BOOZE_SPIT                 # never SV 6665 (its State is a stun pose)
SK_DRUNK = SV_DRUNK
SK_DRUNK_ALT = SHIPPED_KEENED_SKULL
SK_SLOSHED = SHIPPED_SHAFT_GLOW_GOLD
SK_WHIRL = 8377
SK_RUM = 1463
SK_FIREWATER = SHIPPED_LIQUID_FIRE_6
SK_LIT_SPIT = SV_FIRE_BREATH_CONE
SK_EVERMURKY = SHIPPED_KEENED_SKULL
SK_STAGGER = 12200                      # D11 request: the stagger lurch's dust kick

# ===== D12 Guard Fengus (GF) =====

DISPLAY_FENGUS = 11561                  # shared with Mol'dar and Slip'kik
DISPLAY_FENGUS_ALT = 18356              # OgreWarlordSkinRed x2.2 (not built, #32 C)
GF_MARK = SHIPPED_CAT_MARK_RED
GF_MARK_ALT = 3239
GF_FEROCITY = 6682
GF_SHRUG = 4343
GF_CHARGE = 4259
GF_WINDED = 6859
GF_BLOOD_AIR = 32
GF_WHIRL = SK_WHIRL                      # D12 request: Fengus's Whirlwind reuses Kreeg's

# ===== D13 Guard Slip'kik (GS) =====

DISPLAY_SLIPKIK = 11561                 # shared with Mol'dar and Fengus
DISPLAY_KNOT = 14381                    # GoblinMale ext 9831
GODI_TRAP_SPRING = 7121
GODI_BROKEN_TRAP = 5712                 # BrokenFreezingTrap (stock GO 179485)
GODI_FIXED_TRAP = 3073                  # G_FrostTrap (stock GO 179512)
GS_ICE = 4499
GS_FIRE_PATCH = SHIPPED_LIQUID_FIRE_6
GS_DISARM = 252
GS_PARTS = SV_TRAP_PARTS
GS_PARTS_ALT = SHIPPED_TORCH_HELD
GS_CHARGE = 4259
GS_YANK = 11055                         # Scourge Hook: an iron chain cast beam
GS_YANK_ALT = 10906
GS_GOTCHA = 8083
GS_CAUGHT = 6663
GS_FRENZY = 870

# ===== D14 Captain Kromcrush (CK) =====

DISPLAY_KROMCRUSH = 11564               # OgreWarlord gray x2.5
DISPLAY_CAPTAIN = 11564
DISPLAY_REAVER = 10709                  # Ogre black x2.5
DISPLAY_MASTIFF = 12966                 # Hyena x1.3
DISPLAY_MAGELORD = 11537                # OgreMage blue x2.35
CK_SIGN_SHIELDS = SHIPPED_CAT_MARK_BLUE
CK_SIGN_SHIELDS_ALT = SV_ORDER_SQUARE
CK_SIGN_CHASE = SHIPPED_CAT_MARK_GREEN
CK_SIGN_CHASE_ALT = SV_ORDER_TRIANGLE
CK_SIGN_SMASH = SHIPPED_CAT_MARK_RED
CK_SIGN_SMASH_ALT = SV_ORDER_X
CK_SHIELD_STATE = 8024
CK_CHASE_STATE = 6682
CK_MARK = 3239
CK_TEMPER = SHIPPED_RED_AURA
CK_CLEAVE = 39
CK_STOP = 4343
CK_SMASH = 8083                         # D14 request: the Smash 'Em stomp (the King's stomp look)

# ===== D15 / D15H King Gordok + Cho'Rush (KG, HM) =====

DISPLAY_KING = 11583                    # OgreWarlord black x2.8
DISPLAY_CHORUSH_MAGE = 11537            # OgreMage blue x2.35
DISPLAY_CHORUSH_SHAMAN = 11562
DISPLAY_CHORUSH_PRIEST = 11532
DISPLAY_TOTEM = SHIPPED_TOTEM_WINDFURY_DISPLAY
DISPLAY_TOTEM_ALT = SHIPPED_TOTEM_STONESKIN_DISPLAY
DISPLAY_TOTEM_ALT_2 = SHIPPED_TOTEM_HEALING_DISPLAY
DISPLAY_TOTEM_ALT_3 = SHIPPED_TOTEM_MAGMA_DISPLAY
GODI_TRIBUTE = 1387
GODI_CHEST = 41
KG_CHARGE = 4259
KG_STOMP = 8083                         # never the War Stomp 4304 / 2355 State (a stun pose)
KG_STRIKE = 39
KG_TOTEM_ZAP = 36                       # Chain Lightning's blue beam: only the totem's zap (never Void Arc)
KG_TOTEM_LAND = 12200
KG_FLAME_PATCH = SHIPPED_LIQUID_FIRE_6
KG_SWP = 71
KG_LEAP = 12500
KG_EXPLOSION = 965
KG_REND = 372
KG_BLOODLUST = 6682
KG_KNOCKOUT = 149
KG_KNOCKOUT_ALT = 6859
KG_ANGER = SHIPPED_RED_AURA
HM_WHIRL = 8377
HM_YANK = 11055
HM_JUMP_OUT = 867                       # D14 request: a Court Reaver's leap back out
HM_SIGN_RED = SHIPPED_CAT_MARK_RED
HM_SIGN_BLUE = SHIPPED_CAT_MARK_BLUE
HM_SIGN_GREEN = SHIPPED_CAT_MARK_GREEN
HM_SIGN_WHITE = 3239
HM_SIGNS_ALT = SV_ORDER_SIGNS           # the eight order signs, a tuple (not an id)
HM_SUDDEN = 870

# --- Owners (the table the stage report prints; the test pins that every id name has one) -----------------------------

# boss-code prefix -> (boss, the WP that wires it)
BOSS_CODES = {"ZT": "Zevrim Thornhoof", "HS": "Hydrospawn", "LT": "Lethtendris", "AZ": "Alzzin", "TW": "Tendris",
              "IR": "Illyanna", "MK": "Kalendris", "PT": "Prince Tortheldrin", "IM": "Immol'thar", "GM": "Mol'dar",
              "SK": "Kreeg", "GF": "Fengus", "GS": "Slip'kik", "CK": "Kromcrush", "KG": "King Gordok",
              "HM": "King Gordok"}
BOSS_WP = {"Zevrim Thornhoof": "D1", "Hydrospawn": "D2", "Lethtendris": "D3", "Alzzin": "D4 / D4H",
           "Tendris": "D5", "Illyanna": "D6", "Kalendris": "D7", "Prince Tortheldrin": "D8",
           "Immol'thar": "D9 / D9H", "Mol'dar": "D10", "Kreeg": "D11", "Fengus": "D12", "Slip'kik": "D13",
           "Kromcrush": "D14", "King Gordok": "D15 / D15H"}
ALL_BOSSES = tuple(BOSS_WP)

# Boss-code names that hold something other than a SpellVisual id: none (items and creature entries use ITEM_ and
# CREATURE_; displays use DISPLAY_ / GODI_).
NOT_SPELL_VISUAL_NAMES: frozenset[str] = frozenset()

_OWNED = (
    ("Zevrim Thornhoof", "DISPLAY_ZEVRIM", "DISPLAY_THORN_BINDINGS", "DISPLAY_BLOOD_POOL",
     "SV_CORRUPTION", "SHIPPED_RED_AURA"),
    ("Hydrospawn", "SV_WATERSPOUT", "SV_FLOOD_WAVE", "SV_GEYSER", "DISPLAY_HYDROSPAWN", "DISPLAY_HYDROLING"),
    ("Lethtendris", "DISPLAY_LETHTENDRIS", "DISPLAY_PIMGIB", "GODI_WEB", "SHIPPED_WEB_PATCH", "SHIPPED_KEENED_SKULL",
     "SHIPPED_WILD_BOLT_ARCANE"),
    ("Alzzin", "SV_TENDRIL", "SV_VINE_BOND", "SV_CORRUPTION", "SV_DREAM_BLOOM", "DISPLAY_ALZZIN", "DISPLAY_WOLF",
     "DISPLAY_TREE", "DISPLAY_NODE", "DISPLAY_NODE_ALT", "DISPLAY_NODE_ALT_2", "DISPLAY_MINION", "DISPLAY_HEIR",
     "DISPLAY_HEIR_ALT", "DISPLAY_TURNED", "DISPLAY_DREAM_DISC", "CREATURE_FENRUS", "CREATURE_WARPWOOD_GUARDIAN",
     "CREATURE_TURNED", "GODI_VINE", "GODI_SHARD", "GODI_POD", "SHIPPED_FEL_RIFT_GROUND", "SHIPPED_FEL_SPOT",
     "SHIPPED_LIQUID_FIRE_6", "SHIPPED_CAT_MARK_RED", "SHIPPED_KEENED_SKULL", "SHIPPED_NATURE_DISC_DISPLAY"),
    ("Tendris", "DISPLAY_TENDRIS", "DISPLAY_SAPLING", "DISPLAY_PROTECTOR", "GODI_SEED", "GODI_SEED_ALT",
     "SHIPPED_SPLINTER", "SHIPPED_ALARM_PULSE"),
    ("Illyanna", "SV_CONCUSSIVE", "DISPLAY_ILLYANNA", "DISPLAY_FERRA", "GODI_TRAP_FIRE", "GODI_TRAP_ICE",
     "GODI_TRAP_ICE_ALT", "GODI_TRAP_EXPLOSIVE", "SHIPPED_KEENED_SKULL"),
    ("Kalendris", "DISPLAY_KALENDRIS"),
    ("Prince Tortheldrin", "SV_FLAME_SWEEP", "DISPLAY_PRINCE", "SHIPPED_SHAFT_GLOW_RED", "SHIPPED_FROST_GLOW",
     "SHIPPED_INFUSION_GLOW_ARCANE", "SHIPPED_SHAFT_GLOW_BLUE", "SHIPPED_KEENED_SKULL"),
    ("Immol'thar", "SV_CHAIN_HEAT", "DISPLAY_IMMOLTHAR", "DISPLAY_EYE", "DISPLAY_SUMMONER", "DISPLAY_SUMMONER_2",
     "DISPLAY_SUMMONER_3", "DISPLAY_SUMMONER_4", "GODI_PYLON", "GODI_SHARD", "GODI_LIMITER", "GODI_LIMITER_ALT",
     "SHIPPED_ALARM_PULSE"),
    ("Mol'dar", "GODI_OGRE_POST", "GODI_GROUND_RUBBLE", "DISPLAY_MOLDAR", "DISPLAY_MOLDAR_ALT", "ITEM_SHIELD_INTACT",
     "ITEM_SHIELD_CRACKED", "GODI_PILLAR", "GODI_PILLAR_ALT", "GODI_PILLAR_ALT_2", "GODI_RUBBLE", "GODI_RUBBLE_ALT",
     "GODI_DOOR", "SHIPPED_CAT_MARK_BLUE"),
    ("Kreeg", "SV_BOOZE_SPIT", "SV_DRUNK", "SV_FIRE_BREATH_CONE", "DISPLAY_KREEG", "GODI_MUG",
     "DISPLAY_MUG_DISC_GREEN", "DISPLAY_MUG_DISC_EARTH", "DISPLAY_MUG_DISC_HOLY", "DISPLAY_MUG_DISC_FIRE",
     "DISPLAY_MUG_DISC_VOID", "SHIPPED_SHAFT_GLOW_GOLD", "SHIPPED_LIQUID_FIRE_6", "SHIPPED_KEENED_SKULL",
     "SHIPPED_NATURE_DISC_DISPLAY", "SHIPPED_EARTH_DISC_DISPLAY", "SHIPPED_HOLY_DISC_DISPLAY",
     "SHIPPED_FIRE_DISC_DISPLAY", "SHIPPED_VOID_DISC_DISPLAY"),
    ("Fengus", "DISPLAY_FENGUS", "DISPLAY_FENGUS_ALT", "SHIPPED_CAT_MARK_RED"),
    ("Slip'kik", "SV_TRAP_PARTS", "DISPLAY_SLIPKIK", "DISPLAY_KNOT", "GODI_TRAP_ICE", "GODI_TRAP_FIRE",
     "GODI_TRAP_SPRING", "GODI_BROKEN_TRAP", "GODI_FIXED_TRAP", "SHIPPED_LIQUID_FIRE_6", "SHIPPED_TORCH_HELD"),
    ("Kromcrush", "SV_ORDER_X", "SV_ORDER_SQUARE", "SV_ORDER_TRIANGLE", "DISPLAY_KROMCRUSH", "DISPLAY_CAPTAIN",
     "DISPLAY_REAVER", "DISPLAY_MASTIFF", "DISPLAY_MAGELORD", "SHIPPED_CAT_MARK_RED", "SHIPPED_CAT_MARK_BLUE",
     "SHIPPED_CAT_MARK_GREEN", "SHIPPED_RED_AURA"),
    ("King Gordok", "SV_ORDER_X", "SV_ORDER_STAR", "SV_ORDER_SQUARE", "SV_ORDER_TRIANGLE", "SV_ORDER_DIAMOND",
     "SV_ORDER_CIRCLE", "SV_ORDER_MOON", "SV_ORDER_SKULL", "DISPLAY_KING", "DISPLAY_CHORUSH_MAGE",
     "DISPLAY_CHORUSH_SHAMAN", "DISPLAY_CHORUSH_PRIEST", "DISPLAY_TOTEM", "DISPLAY_TOTEM_ALT", "DISPLAY_TOTEM_ALT_2",
     "DISPLAY_TOTEM_ALT_3", "GODI_TRIBUTE", "GODI_CHEST", "SHIPPED_LIQUID_FIRE_6", "SHIPPED_RED_AURA",
     "SHIPPED_CAT_MARK_RED", "SHIPPED_CAT_MARK_BLUE", "SHIPPED_CAT_MARK_GREEN", "SHIPPED_TOTEM_WINDFURY_DISPLAY",
     "SHIPPED_TOTEM_STONESKIN_DISPLAY", "SHIPPED_TOTEM_HEALING_DISPLAY", "SHIPPED_TOTEM_MAGMA_DISPLAY"),
)


def _build_owners() -> dict[str, tuple[str, ...]]:
    owners: dict[str, list[str]] = {}
    for boss, *names in _OWNED:
        for name in names:
            if boss not in owners.setdefault(name, []):
                owners[name].append(boss)
    return {name: tuple(bosses) for name, bosses in owners.items()}


OWNERS = _build_owners()
# The stalker skin every kit helper wears: every boss with a kit helper asks for it.
OWNERS["DISPLAY_INVISIBLE_STALKER"] = ALL_BOSSES

_BOSS_PREFIXES = tuple(f"{code}_" for code in BOSS_CODES)
DISPLAY_NAME_PREFIXES = ("DISPLAY_", "GODI_")


def owners_of(name: str) -> tuple[str, ...]:
    """The boss WPs that wire a constant (a boss-code name has its prefix's boss; the rest are in OWNERS)."""
    if name in OWNERS:
        return OWNERS[name]
    for code, boss in BOSS_CODES.items():
        if name.startswith(f"{code}_"):
            return (boss,)
    return ()


def _spell_visuals() -> set[int]:
    """Every SpellVisual id named above by a boss-code constant (an int constant whose prefix is a boss code)."""
    values = set()
    for name, value in globals().items():
        if name.startswith(_BOSS_PREFIXES) and type(value) is int and name not in NOT_SPELL_VISUAL_NAMES:
            values.add(value)
    return values


# Every stock SpellVisual id above (the SpellVisual existence check): the boss-code constants and the `SV_*_FALLBACK`
# ints minus minted and shipped.
STOCK_SPELL_VISUALS = tuple(sorted(
    (_spell_visuals() | {value for name, value in globals().items()
                         if name.startswith("SV_") and name.endswith("_FALLBACK") and type(value) is int})
    - set(MINTED_SPELL_VISUALS) - set(SHIPPED_SPELL_VISUALS)
    ))

_NOT_STOCK_DISPLAYS = set(MINTED_CREATURE_DISPLAYS) | set(SHIPPED_CREATURE_DISPLAYS)
STOCK_CREATURE_DISPLAYS = tuple(sorted(
    {value for name, value in globals().items()
     if name.startswith("DISPLAY_") and type(value) is int and not name.endswith("_FALLBACK")} - _NOT_STOCK_DISPLAYS))
STOCK_GAMEOBJECT_DISPLAYS = tuple(sorted(
    {value for name, value in globals().items() if name.startswith("GODI_") and type(value) is int
     and not name.endswith("_FALLBACK")} - set(MINTED_GAMEOBJECT_DISPLAYS)))
