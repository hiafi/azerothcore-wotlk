"""
Uldaman build, WP V: the visual ids the boss files use, one place (not loaded on its own: the leading underscore keeps
the package loader from treating it as a declaration file; boss files import it with `from ._visuals import ...`, like
`_common.py` and gnomeregan/_visuals.py). A boss WP asks for a change in its report; nobody else edits this file.

Source: .agents/plans/uldaman-build/uldaman-build.VISUALS-REPORT.md and handoff s3.10 / appendix C (ids, kits, mesh
bounds and textures read, nothing rendered, so every look is unconfirmed until seen in game) with the user rulings of
handoff s10 (s7 ruled as recommended: #27 A the thirteen WRONG or empty looks replaced by the picks, Holy in BM yellow
with a one-constant switch to white, #28 A the four Troll totems cloned as displays 90878-90881).

Five kinds of constant:

- MINTED (client patch-M, by apps/dbc-tools/patch_uldaman_vfx_models.py): `SV_*` (90800-90813) and `DISPLAY_*`
  (90870-90873, 90877 built; 90874-90876 and 90878-90881 DEFERRED to the second half, listed in
  `DEFERRED_CREATURE_DISPLAYS`). They must equal the patch script's constants (lib/test_uldaman_vfx.py pins it), all
  inside the reserved blocks of ids.yaml `uldaman`.
- SHIPPED (already in patch-M or the working copy: Deadmines / Blackrock / Scarlet Monastery / Zul'Farrak /
  Gnomeregan): nothing ships for them. Names start with `SHIPPED_`.
- STOCK: ids that already exist in the 3.3.5 client. Nothing ships and no id is minted.
- TELEGRAPH MARKERS (kit displays 91000-93999: the BM cones, discs, rings) are not named here: the boss files use the
  mod-boss-mechanics registry kinds and `Color(...)`, never a display id. The two color names below are the BM color
  words of README "Colors".
- BOSS-CODE names (the spec's mechanic id prefixes): RV Revelosh, LD the Lost Dwarves, IR Ironaya and the Makers'
  Lights, OS the Obsidian Sentinel, AK the Ancient Stone Keeper, GF Galgann, GK Grimlok, SK the Stone Keepers, AR
  Archaedas, QN the quest NPCs and objects.

Prefixes tell the table of an id: `SV_` / `SHIPPED_` / `<boss code>_` are SpellVisual ids, `DISPLAY_` creature displays,
`GODI_` gameobject displays. A few boss-code names hold something that is NOT a SpellVisual id (a creature display, an
item, an animation, a scale): see `NOT_SPELL_VISUAL_NAMES` and `BOSS_CODE_DISPLAY_NAMES`; the derived tuples skip them.
`*_ALT` / `*_FALLBACK` names are the VR alternates (one-constant swaps if the playtest rejects the pick; `_ALT_2` a
second one). Every minted row has a `*_FALLBACK` (the stock or shipped look).

Ids that must NOT be wired are listed in the test (WRONG_*): SV 5600, 13341, 10658, 13125, 13035, 13069, 13128, 6944,
12851, 861, 9248, 10942, 1506 and 11147 (handoff s3.10 "never wired"). The ladders below name the shipped rungs.

How to wire a SpellVisual: put the id in the custom spell's `SpellVisualID_1`. A STATE look plays on every unit that
carries the aura. An impact kit plays once, so a lasting effect re-casts it every 2-3 s or uses a lasting twin.

Discs: `disc_scale(radius)` is the creature (object) scale of a family disc for a radius in yards (scale = radius / 4.8:
the Ascension quad is 9.6 yd across at 1.0). The marker rings are the truth; every particle scale is a first guess.
"""

# --- Colors (ruling #27 A) ---------------------------------------------------------------------------------------

# BM marker colors (mod-boss-mechanics README "Colors": yellow 245, 200, 40; purple 185, 90, 250). Holy is yellow, which
# reads weakly on Uldaman's sand tile (VR flag 3): ONE constant switches Holy to white if the playtest loses it. The C++
# side mirrors it in MakersLightsLogic.h (`kHolyMarker`, Marker::White for the switch); change both in the same commit.
HOLY_MARKER_COLOR = "yellow"            # the switch: "white" if the yellow is lost on the sand floor
ARCANE_MARKER_COLOR = "purple"
HOLY_MARKER_COLOR_WHITE = "white"       # the value the switch takes
HOLY_TEXT_COLOR = 0xFFD100              # the spec's text colors (emotes, tooltips)
ARCANE_TEXT_COLOR = 0xB060FF
HOLY_TINT = HOLY_TEXT_COLOR             # the Infusion glow tints (CharProc 1 on the body)
ARCANE_TINT = ARCANE_TEXT_COLOR
JADE_TINT = 0x28C878                    # the Jade Spines tint
SHAFT_COLOR_BLUE = 0x3FA9F5             # Revelosh's emote colors (Blue / Gold / Red): information only
SHAFT_COLOR_GOLD = 0xFFD100
SHAFT_COLOR_RED = 0xFF4040

# --- Minted (patch-M) -------------------------------------------------------------------------------------------------

# SpellVisual ids (SpellVisual = Kit = EffectName number where they have them; the patch script has the rows).
SV_SHAFT_GLOW_BLUE = 90800      # State on the right hand: Magic_PreCast_Hand (cyan)
SV_SHAFT_GLOW_GOLD = 90801      # Holy_Precast_High_Hand (gold)
SV_SHAFT_GLOW_RED = 90802       # Fire_Precast_Hand (orange-red)
SV_INFUSION_GLOW_HOLY = 90803   # State: Holy_Precast_High_Hand on both hands + a gold body tint
SV_INFUSION_GLOW_ARCANE = 90804  # State: Magic_PreCast_Hand on both hands + a violet body tint
SV_WILD_BOLT_ARCANE = 90805     # copies of SV 271 / 67 / 13 / 173, cast anims 51-54 -> 32
SV_WILD_BOLT_FIRE = 90806
SV_WILD_BOLT_FROST = 90807
SV_WILD_BOLT_NATURE = 90808
SV_BOULDER_POSE = 90809         # copy of SV 10996 (Boulder) with the throw anim 107 changed to 53 (GolemStone has 53)
SV_CHOKING_SMOKE = 90810        # State: StratholmeFireSmokeEmberM on the Base (smoke; tune the scale in the SVEN)
SV_KEEPER_CORE = 90811          # missile-only copy of SV 67 (no hand kits): the core's flight
SV_JADE_SPINES = 90812          # State: a jade body tint, no particles
SV_DUST_DEVIL = 90813           # State: Cyclone_State at scale 0.45 on the Base (a small cyclone on a player)
MINTED_SPELL_VISUALS = (
    SV_SHAFT_GLOW_BLUE, SV_SHAFT_GLOW_GOLD, SV_SHAFT_GLOW_RED, SV_INFUSION_GLOW_HOLY, SV_INFUSION_GLOW_ARCANE,
    SV_WILD_BOLT_ARCANE, SV_WILD_BOLT_FIRE, SV_WILD_BOLT_FROST, SV_WILD_BOLT_NATURE, SV_BOULDER_POSE,
    SV_CHOKING_SMOKE, SV_KEEPER_CORE, SV_JADE_SPINES, SV_DUST_DEVIL,
)

# Creature displays (CreatureModelData = CreatureDisplayInfo number), built by this stage.
DISPLAY_HOLY_DISC = 90870       # Ascension target_holy_state_projected: gold-olive disc, scale radius / 4.8
DISPLAY_ARCANE_DISC = 90871     # target_arcane_state_projected: violet disc with a cyan core
DISPLAY_EARTH_DISC = 90872      # target_earth_state_projected: tan-orange disc (Stoneskin field)
DISPLAY_SAND_DISC = 90873       # target_sand_state_projected: gray-beige disc (Sand Storm floor)
DISPLAY_CONDUIT = 90877         # UL_TitanEnergy_02 (Ulduar titan energy column): the Keeper's Conduit, attackable
MINTED_CREATURE_DISPLAYS = (DISPLAY_HOLY_DISC, DISPLAY_ARCANE_DISC, DISPLAY_EARTH_DISC, DISPLAY_SAND_DISC,
                            DISPLAY_CONDUIT)
FAMILY_DISC_DISPLAYS = (DISPLAY_HOLY_DISC, DISPLAY_ARCANE_DISC, DISPLAY_EARTH_DISC, DISPLAY_SAND_DISC)

# DEFERRED to the second half (rows NOT built yet: the patch script has no row for them, so a boss wiring them would
# draw nothing until the second half adds them; each has a stock `*_FALLBACK` below).
DISPLAY_FIRE_DISC = 90874       # target_fire_state_projected (optional: fallback SV 90610 / 90651), DEFERRED
DISPLAY_KEG = 90875             # DarkIronKegWStand01 at creature scale 0.5 to 0.6 (Galgann's charge), DEFERRED
DISPLAY_KEG_BROKEN = 90876      # DarkIronKegBroken01 at scale 0.4 (the blown charge, a display swap), DEFERRED
DISPLAY_TOTEM_STONESKIN = 90878  # clone of Troll Earth totem 30761 with model info 0.7 / 1.5 (s7 #28 A), DEFERRED
DISPLAY_TOTEM_WINDFURY = 90879   # clone of Air 30760, DEFERRED
DISPLAY_TOTEM_HEALING = 90880    # clone of Water 30763, DEFERRED
DISPLAY_TOTEM_MAGMA = 90881      # clone of Fire 30762, DEFERRED
DEFERRED_CREATURE_DISPLAYS = (DISPLAY_FIRE_DISC, DISPLAY_KEG, DISPLAY_KEG_BROKEN, DISPLAY_TOTEM_STONESKIN,
                              DISPLAY_TOTEM_WINDFURY, DISPLAY_TOTEM_HEALING, DISPLAY_TOTEM_MAGMA)
# Their stock fallbacks (what a boss uses until the rows exist; the totems' alternates have model info rows).
DISPLAY_KEG_FALLBACK = 26252    # PowderKegFused (Zul'Farrak), creature scale 2.0
DISPLAY_TOTEM_STONESKIN_FALLBACK = 4588   # the old elemental totems (3.3 yd, 1 / 1 model info)
DISPLAY_TOTEM_WINDFURY_FALLBACK = 4590
DISPLAY_TOTEM_HEALING_FALLBACK = 4587
DISPLAY_TOTEM_MAGMA_FALLBACK = 4589
DISPLAY_TOTEM_STONESKIN_ALT = 19073       # the Draenei crystal totems (2.7 yd, 1 / 1)
DISPLAY_TOTEM_WINDFURY_ALT = 19071
DISPLAY_TOTEM_HEALING_ALT = 19075
DISPLAY_TOTEM_MAGMA_ALT = 19074

DISC_QUAD_RADIUS = 4.8          # the family discs are 9.6 yd quads at creature scale 1.0 (VR: 4 vertices, 9.6 x 9.6)


def disc_scale(radius_yards: float) -> float:
    """Creature scale of a family disc for a radius in yards (scale = radius / 4.8)."""
    return radius_yards / DISC_QUAD_RADIUS


# Scale hints set on the creature, not in the DBC (floats on purpose: not ids).
FROG_SCALE_RANGE = (3.0, 4.0)   # Revelosh's Backfire frog: the transform replaces the display, so the script passes it
KEG_SCALE_RANGE = (0.5, 0.6)    # CDI 90875 (2.7 yd model) -> 1.4 to 1.6 yd
KEG_BROKEN_SCALE = 0.4
CONDUIT_SCALE_RANGE = (2.0, 3.0)  # CDI 90877 (1.5 x 2.5 x 3.3 yd): the rise is the client's scale blend from 0.1
CONDUIT_MODEL_INFO = (0.9, 1.5)   # radius, reach of 90877 (set by the patch SQL; attackable)
FLAT_MODEL_INFO = (0.5, 0.5)      # radius, reach of every disc (set by the patch SQL; melee must not see them)
IRONAYA_SCALE = 1.2             # CDI 6089 TitanFemale x1.2 (information only; the display row holds it)
STAND_SCALE = 1.0

# --- Shipped (patch-M and the working copy) ---------------------------------------------------------------------------

SHIPPED_HOLY_ZONE_4 = 90509             # holyzone State on a stalker, 4 yd (Rune Floor, Judgment runes on heroic)
SHIPPED_HOLY_ZONE_5 = 90510
SHIPPED_HOLY_ZONE_6 = 90511
SHIPPED_HOLY_ZONE_8 = 90512             # the 8 yd hammer circle
SHIPPED_HOLY_PILLAR = 90563             # Scarlet Monastery 2.9 yd holy pillar (the Conduit's optional rise)
SHIPPED_ARCANE_ZONE_6 = 90653           # target_arcane_state_centeronly 6 yd (no 4 or 5 yd rung)
SHIPPED_ARCANE_ZONE_7 = 90654
SHIPPED_ARCANE_ZONE_8 = 90655
SHIPPED_ARCANE_ZONE_9 = 90656
SHIPPED_RING_HOLY = 90614               # Odyn yellow ring 3.8 yd (State; the Infusion mark)
SHIPPED_RING_ARCANE = 90657             # Odyn purple ring 3.8 yd
SHIPPED_HAMMER_FALL = 90044             # Execution Sentence: the vertical holy hammer (State)
SHIPPED_HAMMER_BURST = 90045            # its burst on the end
SHIPPED_HAMMER_LIGHTS = 90040           # Light's Hammer: hammer missile and an area burst (the alternate)
SHIPPED_LAVA_6 = 90608                  # Blackrock lava ring 6 yd (the thrown Magma totem's landing)
SHIPPED_LAVA_8 = 90610                  # magmazone 8 yd (the Magma field)
SHIPPED_FIRE_CRACK = 90651              # groundcrack_fire_state: a 10.3 yd quad (Burning Rubble, the Warders' crack)
SHIPPED_SAND_PIT_RUBBLE = 90700         # Zul'Farrak sand pit, 12 yd across (Rubble)
SHIPPED_SAND_PIT = 90701                # 8 yd across (Pit)
SHIPPED_CHAIN_BOLT = 90705              # Zul'Farrak Chain Bolt copy with anim 32 (a trogg pose)
SHIPPED_WATER_DISC_DISPLAY = 90830      # Zul'Farrak water disc (creature display; the Healing Spring field, scale 1.67)

SHIPPED_SPELL_VISUALS = (
    SHIPPED_HOLY_ZONE_4, SHIPPED_HOLY_ZONE_5, SHIPPED_HOLY_ZONE_6, SHIPPED_HOLY_ZONE_8, SHIPPED_HOLY_PILLAR,
    SHIPPED_ARCANE_ZONE_6, SHIPPED_ARCANE_ZONE_7, SHIPPED_ARCANE_ZONE_8, SHIPPED_ARCANE_ZONE_9, SHIPPED_RING_HOLY,
    SHIPPED_RING_ARCANE, SHIPPED_HAMMER_FALL, SHIPPED_HAMMER_BURST, SHIPPED_HAMMER_LIGHTS, SHIPPED_LAVA_6,
    SHIPPED_LAVA_8, SHIPPED_FIRE_CRACK, SHIPPED_SAND_PIT_RUBBLE, SHIPPED_SAND_PIT, SHIPPED_CHAIN_BOLT,
)
SHIPPED_CREATURE_DISPLAYS = (SHIPPED_WATER_DISC_DISPLAY,)

# The Holy and Arcane ground-look ladders: radius in yards -> SpellVisual id (the shipped fallback when the family disc
# is rejected). The Arcane ladder has no 4 or 5 yd rung: the heroic runes (4 yd) and the normal runes (5 yd) use the 6
# yd rung under the true-size BM marker.
HOLY_ZONE_LADDER = {4: SHIPPED_HOLY_ZONE_4, 5: SHIPPED_HOLY_ZONE_5, 6: SHIPPED_HOLY_ZONE_6, 8: SHIPPED_HOLY_ZONE_8}
ARCANE_ZONE_LADDER = {6: SHIPPED_ARCANE_ZONE_6, 7: SHIPPED_ARCANE_ZONE_7, 8: SHIPPED_ARCANE_ZONE_8,
                      9: SHIPPED_ARCANE_ZONE_9}
ARCANE_ZONE_SMALL_RUNG = SHIPPED_ARCANE_ZONE_6

# ===== Revelosh =====

DISPLAY_REVELOSH = 5945                 # Troglodyte purple x1.5 (2.0 x 2.3 x 3.0 yd); model info 1.21 / 2.25
DISPLAY_FROG = 901                      # Frog (0.5 yd): the Backfire transform, FROG_SCALE_RANGE
DISPLAY_FROG_2 = 1924
DISPLAY_FROG_3 = 6295
DISPLAY_FROG_4 = 6297                   # the one Zul'Farrak uses
RV_BOLT_ARCANE = 271                    # Wild Bolt hand effects + missile + chest impact (no cast pose on a trogg)
RV_BOLT_FIRE = 67
RV_BOLT_FROST = 13
RV_BOLT_NATURE = 173
RV_BOLT_ARCANE_ALT = SV_WILD_BOLT_ARCANE   # the minted copies with the trogg cast pose (anim 32)
RV_BOLT_FIRE_ALT = SV_WILD_BOLT_FIRE
RV_BOLT_FROST_ALT = SV_WILD_BOLT_FROST
RV_BOLT_NATURE_ALT = SV_WILD_BOLT_NATURE
RV_ARC_BLUE = 11653                     # Arc Lattice: SV on both ends of a pair + the chain below from a stalker
RV_ARC_CHAIN = 36                       # ShockLightning cast chain (width 0.38), the beam between the pair
RV_ARC_CHAIN_ALT = 8371                 # a channel chain (ShockLightning 0.5)
RV_RUNE_GOLD = SHIPPED_HOLY_ZONE_4      # Rune Floor: the 4 yd gold zone State on a stalker (SV 13125 is WRONG)
RV_RUNE_GOLD_ALT = SHIPPED_RING_HOLY    # Odyn yellow ring (3.8 yd across, too small)
RV_RECOIL = 1463                        # Self Destruct: FireNova ring + Bomb_ExplosionA (SV 13035 is WRONG)
RV_RECOIL_ALT = 2519                    # a small chest fire burst
RV_BACKFIRE = 12780                     # polymorph puff + aura 56 to a frog display
RV_BACKLASH = 153                       # shadow puff at the head (Backfire burst, Shaft plant burst)
RV_STUN = 6859                          # StunSwirl_State_Head (the trogg has no anim 14: swirl only)
RV_SHAFT_ARC = 8371                     # the Shaft's arc: a channel chain from the Shaft unit (a stalker) to the target
RV_SHAFT_GLOW_BLUE = SV_SHAFT_GLOW_BLUE
RV_SHAFT_GLOW_GOLD = SV_SHAFT_GLOW_GOLD
RV_SHAFT_GLOW_RED = SV_SHAFT_GLOW_RED
RV_SHAFT_GLOW_BLUE_FALLBACK = 6589      # the Glowy whole-body tints (blue 0x2D32FF, orange 0xFF9B06, red 0xFF0000)
RV_SHAFT_GLOW_GOLD_FALLBACK = 6591
RV_SHAFT_GLOW_RED_FALLBACK = 6539
RV_SPARK_BODY_BLUE = SV_SHAFT_GLOW_BLUE     # Wild Spark bodies: the same rows on a stalker (11686)
RV_SPARK_BODY_GOLD = SV_SHAFT_GLOW_GOLD
RV_SPARK_BODY_RED = SV_SHAFT_GLOW_RED
RV_SPARK_BODY_ALT = 12528               # Treasure Sparkle (sparkle_a State on the Base)
RV_HELD_ITEM = 5304                     # item entry: "Monster - Staff, Large Metal Shaft" (display 5098), his weapon
RV_HELD_ITEM_DISPLAY_INFO = 5098        # ItemDisplayInfo of that stave (information only)

# ===== The Lost Dwarves =====

DISPLAY_BAELOG = 5710                   # DwarfMale (player model: every anim and attachment)
DISPLAY_ERIC = 5708
DISPLAY_OLAF = 5709                     # x1.2; model info 0.416 / 1.8
LD_VOLLEY = 10384                       # Arrow Volley on each target spot (violet-tinged arcane arrows) + the BM circle
LD_VOLLEY_ALT = 567                     # Multi-Shot: a plain arrow missile
LD_CHARGE = 2416                        # Eric's charge: Sprint cast and missile
LD_IMPACT = 392                         # laps, bounce, pin: anim 16 cast, impact anim 121, shake 3
LD_SHIELD_GUARD = 8024                  # Spell Shield: a lasting State while Olaf guards
LD_SHIELD_START = 345                   # DefensiveStance impact: a one-shot at the turn (never the lasting look)
LD_BASH = 1103                          # Shield Bash pulse
LD_BOUNCE = 145                         # Shield Bounce burst (8 yd)
LD_PIN = 5287                           # SlowingStrike impact + a slow state while it lasts
LD_DAZED = 84                           # Sap stars over the head

# ===== Ironaya and the Makers' Lights =====

DISPLAY_IRONAYA = 6089                  # TitanFemale x1.2 (1.8 x 4.1 x 8.9 yd); model info 1.376 / 3.6
IR_DISC_HOLY = DISPLAY_HOLY_DISC        # hammer 8 yd, runes 5 / 4 yd; disc_scale(r)
IR_DISC_ARCANE = DISPLAY_ARCANE_DISC    # same radii
IR_RING_HOLY = SHIPPED_RING_HOLY        # Infusion mark under each player (long); also the Makers' Brand ring pair
IR_RING_ARCANE = SHIPPED_RING_ARCANE
IR_GLOW_HOLY = SV_INFUSION_GLOW_HOLY    # optional body glow on top of the ring
IR_GLOW_ARCANE = SV_INFUSION_GLOW_ARCANE
IR_HAMMER = SHIPPED_HAMMER_FALL         # gold hammer on both colors (the disc names the color)
IR_HAMMER_BURST = SHIPPED_HAMMER_BURST
IR_HAMMER_ALT = SHIPPED_HAMMER_LIGHTS
IR_SHIELD = 784                         # Judgment shield: HolyDivineShield_State gold bubble (SV 13128 is red: WRONG)
IR_SHIELD_ALT = 7519                    # ManaShield_State
IR_STONE = 2111                         # Stone (2 s, pulses): Kick impact + a gray tint State
IR_STONE_ALT = 1845                     # the stock Stoned tint
IR_CHANNEL_CHAIN = 10165                # Judgment channel: Spirit Shackle (Beam_ChainGold) from Ironaya to each rune
IR_CHANNEL_ALT = 126
IR_BRAND_BURST = 3400                   # Holy Fire once at the Makers' Brand apply (the ring carries the duration)
IR_WRATH = 12986                        # Wrath of Light jump: gold hands, HealBeam chain, impact
IR_CONDUIT = DISPLAY_CONDUIT            # the Keeper's Conduit (attackable; CONDUIT_SCALE_RANGE)
IR_CONDUIT_RISE_PILLAR = SHIPPED_HOLY_PILLAR  # optional 2.9 yd holy pillar on the rise
IR_CONDUIT_FALLBACK_STALKER = 11686     # fallback: an invisible stalker + IR_CONDUIT_RISE_PILLAR

# ===== The Obsidian Sentinel =====

DISPLAY_SENTINEL = 5285                 # GolemStone obsidian x1.5; model info 1.545 / 2.25
DISPLAY_SHARD = 3731                    # Obsidian Shard / Reforging Shard (x0.5; model info 2.0 / 2.52)
OS_GLOW_RED = 6539                      # Destruction (tint 0xFF0000; flares carry it on a dark skin)
OS_GLOW_BLUE = 6589                     # Preservation
OS_GLOW_AMBER = 6591                    # Excavation
OS_SLAM = 8083                          # Ground Slam ring, shake 6 (the BM 15 yd disc carries the radius)
OS_DONUT = 13486                        # Kologarn's shockwave on the Sentinel (the BM donut is the shape)
OS_DONUT_ALT = 10703
OS_RUBBLE = SHIPPED_SAND_PIT_RUBBLE     # lasting Rubble 6 yd (SV 13341 is WRONG)
OS_PIT = SHIPPED_SAND_PIT               # Pit 5 yd
OS_SPRAY = 14013                        # optional dirt and rock spray (burrowearth_brown_missile State)
OS_RUBBLE_ALT = SHIPPED_FIRE_CRACK
OS_THROW = 1783                         # Splinter throw
OS_BURROW = 7473                        # Excavation shard burrow
OS_REFORGE = 11399                      # Renewing Beam channel from the shard to the Sentinel (SV 12851 is WRONG)
OS_REFORGE_ALT = 7864                   # Levitate beam
OS_LANCE = 9204                         # Glass Lance: WhiteBeam channel + a blue arcs State; also from each shard
OS_RECONSTITUTE = 10040                 # heal glow at the base

# ===== The Ancient Stone Keeper =====

DISPLAY_KEEPER = 10798                  # GolemStone sand x1.3; model info 1.339 / 1.95
AK_WALL = 1803                          # Cyclone_State on a row of stalkers every 5 yd (the wall of sand)
AK_WALL_ALT = 7437                      # SandVortex_State_Base (particles only)
AK_SWEEP_END = 13495                    # dust nova ring at the end of the stalkers' run (SV 9248 is WRONG)
AK_SWEEP_ALT = 7431
AK_STORM = 1803                         # Sand Storm: the cyclone (2.5 yd radius) + AK_STORM_DISC + the BM 5 yd disc
AK_STORM_DISC = DISPLAY_SAND_DISC       # scale disc_scale(5.0) is 1.04
AK_SANDS = 7431                         # Scouring Sands (the BM cone 60 is exact)
AK_DEVIL = SV_DUST_DEVIL                # Dust Devil on a player (a small cyclone)
AK_DEVIL_FALLBACK = 1803                # the full-size cyclone

# ===== Galgann Firehammer =====

DISPLAY_GALGANN = 6059                  # DwarfMale ext 4025; model info 0.347 / 1.5
GF_FUSE = 10141                         # stratholmefiresmokeembers State x0.35 on the invisible runner (SV 6944 WRONG)
GF_FUSE_ALT = 12528
GF_FUSE_ALT_2 = 9112
GF_BLAST = 1463                         # Self Destruct on a stalker at the charge
GF_BLAST_ALT = 889
GF_FALL = 7443                          # falling rock: a dirt spray at the wall ...
GF_FALL_RING = 13495                    # ... plus a dust ring
GF_RUBBLE = SHIPPED_FIRE_CRACK          # Burning Rubble (lasting) + the BM 180 degree cone
GF_BOMB = 3819                          # Firebomb throw
GF_AMPLIFY = 1505                       # Amplify Flames
GF_SMOKE = 2718                         # Choking Smoke (Ghost_state wisps)
GF_SMOKE_ALT = SV_CHOKING_SMOKE         # the minted smoke row
GF_KEG = DISPLAY_KEG                    # Blasting Charge keg (DEFERRED row); until then DISPLAY_KEG_FALLBACK at scale 2
GF_KEG_BROKEN = DISPLAY_KEG_BROKEN

# ===== Grimlok =====

DISPLAY_GRIMLOK = 11165                 # Troglodyte x2.0; model info 1.61 / 3.0
DISPLAY_BASILISK = 4486                 # Jadespine Basilisk x0.85
GK_TOTEM_STONESKIN = DISPLAY_TOTEM_STONESKIN    # DEFERRED clones; fallbacks above
GK_TOTEM_WINDFURY = DISPLAY_TOTEM_WINDFURY
GK_TOTEM_HEALING = DISPLAY_TOTEM_HEALING
GK_TOTEM_MAGMA = DISPLAY_TOTEM_MAGMA
GK_RING_STONESKIN = DISPLAY_EARTH_DISC  # field ring 8 yd (brown); the BM has no brown (orange is the fallback)
GK_RING_HEALING = SHIPPED_WATER_DISC_DISPLAY    # Zul'Farrak water disc (scale 1.67) or the BM blue disc
GK_RING_MAGMA = SHIPPED_LAVA_8          # magmazone 8 yd; Windfury is the BM white disc
GK_SPIKE_ERUPT = 12718                  # Ground Spike on each player (SV 10658 is empty: WRONG)
GK_SPIKE_ERUPT_ALT = 7443
GK_CHAIN = SHIPPED_CHAIN_BOLT           # Chain Bolt with the trogg pose
GK_CHAIN_ALT = 36
GK_BLOODLUST = 6682
GK_ARC = 8371                           # heroic arcs between living totems (one channel per pair, up to 6)
GK_ARC_ALT = 10165
GK_SPINES = SV_JADE_SPINES              # Jade Spines stacks (plus +3 percent object scale per stack in script)
GK_TOTEM_LANDING = 3819                 # the thrown Magma totem ...
GK_TOTEM_LANDING_RING = SHIPPED_LAVA_6  # ... and its 6 yd ring

# ===== The Stone Keepers =====

DISPLAY_KEEPER_SK = 10805               # GolemStone sand x1.75 (2.8 x 5.6 x 5.8 yd); model info 1.80 / 2.63
SK_TRAMPLE = 8083                       # Ground Slam ring (SV 672 is a 1.1 yd crescent)
SK_TRAMPLE_ALT = 672
SK_CORE_BURST = 1463
SK_CORE_FLIGHT = SV_KEEPER_CORE         # the core flies from the corpse to the heir
SK_CORE_FLIGHT_FALLBACK = 67
SK_FAULT = 10703                        # Fault Line: a dust burst on the Keeper plus the BM line 4 x 30 yd
SK_BOULDER = SV_BOULDER_POSE            # Boulder (2 yd rock) with the golem's cast anim 53
SK_BOULDER_FALLBACK = 10996
SK_SHELL = 5787                         # Granite Shell: a tinted State
SK_SHELL_ALT = 8024                     # a visible bubble
SK_DORMANT = 1845                       # the Stoned dark gray tint State

# ===== Archaedas =====

DISPLAY_ARCHAEDAS = 5988                # StoneKeeper x1.5 (3.3 x 6.5 x 11.4 yd); model info 0.525 / 3.0
DISPLAY_CUSTODIAN = 6025                # earthen walkers: DwarfMale x1.5 with stone equipment
DISPLAY_GUARDIAN = 6026
DISPLAY_WARDER = 5989                   # Vault Warder: GolemStone sand x1.5
AR_WAKE_BEAM = 1843                     # SoulFunnel hand + purple chain from Archaedas to each woken statue
AR_WAKE_BEAM_ALT = 10165                # a gold chain (reads titan)
AR_WHIRL = 8182                         # Guardians' whirl (anim 126, they are player-model dwarves)
AR_CRACK_FIRE = SHIPPED_FIRE_CRACK      # Warders' crack: a trail of stalkers behind each Warder (SV 13341 is WRONG)
AR_CRACK_DUST = 14013
AR_TREMOR = 858
AR_HARDEN_SLOW = 68                     # the slow: Slow_Impact_Base gray dust (SV 861 is a stun pose: WRONG)
AR_HARDEN_STONE = 2111                  # the stone at the end
AR_SHATTER = 1463                       # Shatterpoint burst on a stalker at the crossing
AR_GLOW_HOLY = SV_INFUSION_GLOW_HOLY    # hard mode walker glow (plus the rings)
AR_GLOW_ARCANE = SV_INFUSION_GLOW_ARCANE
AR_RING_HOLY = SHIPPED_RING_HOLY
AR_RING_ARCANE = SHIPPED_RING_ARCANE

# ===== Quest NPCs and objects =====

DISPLAY_EXPLORER_ENTRANCE = 1665        # Greywhisker's look (DwarfMale ext 379); info 0.347 / 1.5
DISPLAY_EXPLORER_ENTRANCE_ALT = 1650    # Archaeologist Flagongut (ext 360)
DISPLAY_EXPLORER_END = 1650             # a second look so the two read as different people
DISPLAY_EXPLORER_END_ALT = 16381        # the TBC female set
DISPLAY_EXPLORER_END_ALT_2 = 2049       # Librarian Mae Paledust (DwarfFemale ext 664)
DISPLAY_EXPLORER_RANDOM = (16379, 16380, 16381, 16382)   # the TBC set for random models
GODI_CHEST = 1                          # Chest02 (Krom Stoutarm's Chest, Baelog's Chest)
GODI_CHEST_GARRETT = 10                 # Chest01
GODI_CHEST_ANCIENT = 1387               # G_ChestTitan (Solution to Doom)
GODI_URN = 52                           # TitanVase01 (Carved Stone Urn x14)
GODI_URN_ALT = 53
GODI_MAP = 1369                         # G_UldamanMap
GODI_DOOR = 1370                        # UldamanDoor01
GODI_ALTAR = 2490                       # StoneKeeperAltar

# ===== Shared =====

DISPLAY_INVISIBLE_STALKER = 11686       # the stalker skin every kit helper wears

# Boss-code names that do NOT hold a SpellVisual id (creature displays, items, scales, anims).
BOSS_CODE_DISPLAY_NAMES = frozenset({
    "IR_DISC_HOLY", "IR_DISC_ARCANE", "IR_CONDUIT", "IR_CONDUIT_FALLBACK_STALKER", "AK_STORM_DISC", "GF_KEG",
    "GF_KEG_BROKEN", "GK_TOTEM_STONESKIN", "GK_TOTEM_WINDFURY", "GK_TOTEM_HEALING", "GK_TOTEM_MAGMA",
    "GK_RING_STONESKIN", "GK_RING_HEALING",
})
NOT_SPELL_VISUAL_NAMES = frozenset({"RV_HELD_ITEM", "RV_HELD_ITEM_DISPLAY_INFO"}) | BOSS_CODE_DISPLAY_NAMES

_BOSS_PREFIXES = ("RV_", "LD_", "IR_", "OS_", "AK_", "GF_", "GK_", "SK_", "AR_", "QN_")


def _spell_visuals() -> set[int]:
    """Every SpellVisual id named above by a boss-code constant (an int constant whose prefix is a boss code)."""
    values = set()
    for name, value in globals().items():
        if name.startswith(_BOSS_PREFIXES) and type(value) is int and name not in NOT_SPELL_VISUAL_NAMES:
            values.add(value)
    return values


# Every stock SpellVisual id above (the SpellVisual existence check): the boss-code constants minus minted and shipped.
STOCK_SPELL_VISUALS = tuple(sorted(_spell_visuals() - set(MINTED_SPELL_VISUALS) - set(SHIPPED_SPELL_VISUALS)))

_NOT_STOCK_DISPLAYS = (set(MINTED_CREATURE_DISPLAYS) | set(DEFERRED_CREATURE_DISPLAYS)
                       | set(SHIPPED_CREATURE_DISPLAYS))
STOCK_CREATURE_DISPLAYS = tuple(sorted(
    ({value for name, value in globals().items() if name.startswith("DISPLAY_") and type(value) is int}
     | set(DISPLAY_EXPLORER_RANDOM)) - _NOT_STOCK_DISPLAYS))
STOCK_GAMEOBJECT_DISPLAYS = tuple(sorted({
    value for name, value in globals().items() if name.startswith("GODI_") and type(value) is int
}))
