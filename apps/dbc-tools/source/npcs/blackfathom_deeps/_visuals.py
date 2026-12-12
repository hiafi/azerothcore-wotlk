"""
Blackfathom Deeps build, WP V: the visual ids the encounter files use, one place (not loaded on its own: the leading
underscore keeps the package loader from treating it as a declaration file; boss files import it with
`from ._visuals import ...`, like `_common.py` and razorfen_kraul/_visuals.py). A boss WP asks for a change in its
report; nobody else edits this file.

Source: .agents/plans/blackfathom-deeps-build/blackfathom-deeps-build.VISUALS-REPORT.md (Part 1 per boss, Part 2 new
rows, the per-boss id list) and HANDOFF s3.10 with the user rulings of s7 #14 and #28 (recommended, ruled 2026-12-11):

- #28 A: VR's picks with the WRONG ones replaced; the pufferfish is the Ascension model already in patch-CP (CDI
  90732 green, 90733 red); the Twilight Reliquary is the stock Twilight Tablet GODI 6419 (6420 the alternate); the
  murk is a tinted fog (a black radiation fog copy, SV_MURK; the ruled reuse of SV 90559 stays as its fallback); the
  net unit (CDI 90731, stock Net_State model) and the rod (CDI 90730, stock naga trident) are the only two other new
  displays. No new GODI. CDI / CMD 90734-90739 stay unused (the entrance shaman keeps stock CDI 20004).
- #14 A: the water-decal smoke is the user's; this file names BOTH ways (the registry marker and the disc creature) and
  `disc_scale`; no boss wires a marker on water or on the pool floor until the smoke answer is recorded (rule 108).

Ids, kits, mesh bounds and textures were read, nothing was rendered, so every look is unconfirmed until seen in game.

Kinds of constant (as razorfen_kraul/_visuals.py):

- MINTED (client patch-M, by apps/dbc-tools/patch_blackfathom_deeps_vfx_models.py): `SV_*` (94110-94120) and the
  creature displays `DISPLAY_ROD`, `DISPLAY_NET`, `DISPLAY_PUFFER`, `DISPLAY_PUFFER_RED`. They must equal the patch
  script's constants (lib/test_blackfathom_deeps_vfx.py pins it), all inside the reserved block of ids.yaml
  `blackfathom_deeps`. Every minted SpellVisual has a stock or shipped `*_FALLBACK` where one exists.
- SHIPPED (already in patch-M or the working copy: earlier builds): `SHIPPED_*`.
- STOCK: ids that already exist in the 3.3.5 client. Nothing ships.
- TELEGRAPH MARKERS (kit displays 91000-93999) are not named here: the boss files use the mod-boss-mechanics registry
  kinds and `Color(...)`.
- BOSS-CODE names (the spec's mechanic id prefixes): BA Baron Aquanis, GH Ghamoo-ra, SA Sarevess, GE Gelihast, LJ Lorgus
  Jett, KE Kelris, SE Old Serra'kis, AK Aku'mai, VO The Void (the hard mode).

Prefixes tell the table of an id: `SV_` / `SHIPPED_` / `<boss code>_` are SpellVisual ids, `DISPLAY_` creature
displays, `GODI_` gameobject displays. Floats are scales and never ids. `*_ALT` / `*_ALT_2` are VR alternates
(one-constant swaps if the playtest rejects the pick).

Looks that must NOT be wired (HANDOFF s3.10 "never wired"; the test pins them): Tidal Wave 37730 (SV 6779: a frost
breath and an ice impact, nothing travels), Overload 29768 (SV 7678) and 61869 (SV 13035) (a chest impact and a
beam), Water Breathing 7178 (SV 633: a potion drink) as the pool aura, Spout 37433 at stock size (SV 8669 draws 62 yd;
only the scaled copy SV_SPOUT is wired), Threshalisk Charge 35385 (SV 3783) and Rush 37359 (SV 8750) as the rush, and
SV 2619 (Corrosive Acid Breath, Razorfen Downs's donor: use SHIPPED_ACID_CONE 94052). Never a Sleep State (SV 87 is
animation only).

SCALES (read before wiring a display): `Unit::SetDisplayId(id, scale)` sets the OBJECT scale and the client multiplies
it by the display row's own CreatureModelScale. `creature_model_info` radius and reach are the values AT OBJECT SCALE 1
and the core multiplies them by the object scale.
"""

# --- Colors -----------------------------------------------------------------------------------------------------------

# BM marker colors (mod-boss-mechanics README "Colors"). Soak and Stack are blue and the pale blue washes out on the
# sand and shell floors (VR "Ground markers"): where a boss needs a stronger read it asks for a color in its report.
MARKER_DEFAULT = "red"                  # what hurts: Spout line, rod lines, Overload, Blast cone, puddles
MARKER_GET_IN = "blue"                  # get-in: Soak, Stack, pool washes, the calm rock
MARKER_LINGERING = "yellow"             # a lingering harmless zone
BM_COLORS = ("red", "yellow", "blue", "purple", "orange", "green", "teal", "white", "black")

# --- Minted (patch-M) -------------------------------------------------------------------------------------------------

# SpellVisual ids. The patch script has the rows (SpellVisual = Kit = EffectName number where they have them).
SV_SWELL_FLOOD = 94110          # StateKit: the Ascension flood wave State at 0.7 (the Baron's Swell on a rock)
SV_SURGE = 94111                # a copy of SV 13223 (Tidal Wave 62653's Wave_Water missile) without the ice impact
SV_SPAT_SPLASH = 94112          # a copy of SV 8331 (Water Spout splash at the target) without the ice impact
SV_SPAT_BUBBLE = 94113          # a copy of SV 8754's State only: a water bubble on the chest (Waterlogged, heroic)
SV_CALM_ROCK = 94114            # StateKit: waterbubble at 1.0 (3.9 yd sphere): the calm rock's garnish
SV_PATCH_BUBBLE = 94115         # StateKit: waterbubble at 0.8 (3.1 yd sphere): Ghamoo-ra's 3 yd orb patch
SV_SPOUT = 94116                # a copy of SV 8669 (Cast and State kit) with the breath at scale 1.6 (about 35 yd)
SV_GEYSER = 94117               # InstantAreaKit: the geyser impact at 0.7 (about 8 yd, a 4 yd radius)
SV_SHELL = 94118                # StateKit: ShellShield_State_Base at 2.7 (Ghamoo-ra's shell, about 4.5x the WC turtle)
SV_OVERLOAD = 94119             # a copy of SV 10650 whose Lightning Nova ring is scale 0.5 (about 8 yd)
SV_MURK = 94120                 # StateKit: BlackRadiationFog at 3.0 (about 8 yd of ink-dark fog; The Void wears it too)
MINTED_SPELL_VISUALS = (SV_SWELL_FLOOD, SV_SURGE, SV_SPAT_SPLASH, SV_SPAT_BUBBLE, SV_CALM_ROCK, SV_PATCH_BUBBLE,
                        SV_SPOUT, SV_GEYSER, SV_SHELL, SV_OVERLOAD, SV_MURK)
MINTED_GAMEOBJECT_DISPLAYS = ()  # ruling #28 A: no new GODI (the Reliquary is the stock Twilight Tablet)

# Creature displays (CreatureDisplayInfo = CreatureModelData id where one row each; the two pufferfish share a model).
DISPLAY_ROD = 90730             # the stock naga trident doodad model, 2.84 yd tall upright
DISPLAY_NET = 90731             # the stock Net_State model (a draped net 2.4 x 2.4 x 1.6 yd, Deadmines net texture)
DISPLAY_PUFFER = 90732          # the Ascension pufferfish (patch-CP), green skin, CreatureModelScale 0.3
DISPLAY_PUFFER_RED = 90733      # the same model, red skin
MINTED_CREATURE_DISPLAYS = (DISPLAY_ROD, DISPLAY_NET, DISPLAY_PUFFER, DISPLAY_PUFFER_RED)

# Their fallbacks (what a boss uses if the playtest rejects the minted look); 0 means none (the BM shape is the truth).
SV_SWELL_FLOOD_FALLBACK = 94001         # shipped Dire Maul flood wave at 1.5 (about 20 x 26 yd: oversize for a rock)
SV_SURGE_FALLBACK = 13223               # stock, with its ice impact
SV_SPAT_SPLASH_FALLBACK = 8331
SV_SPAT_BUBBLE_FALLBACK = 8754          # stock, with its hands and ice impact
SV_CALM_ROCK_FALLBACK = 8403            # stock waterbubble at 2.0 (a 7.8 yd sphere)
SV_PATCH_BUBBLE_FALLBACK = 8403
SV_GEYSER_FALLBACK = 94002              # shipped, about 5 yd
SV_SHELL_FALLBACK = 94050               # shipped WC shell at 0.6 (sized for a 4.4 yd turtle)
SV_OVERLOAD_FALLBACK = 11674            # stock Lightning Nova copy at 0.35 (a chest impact, small)
SV_MURK_FALLBACK = 90559                # the ruled reuse of ruling #28 A: Dream Mist 9 yd (green)

# Scale hints set on the creature or object, not in the DBC (floats on purpose: not ids).
BARON_SCALE = 5.0                       # VR flag 2: swamps his rocks at 7.5x with the CDI scale: confirm in game
GHAMOORA_SCALE = 3.0
SAREVESS_SCALE = 1.3
ORACLE_SCALE = 1.3
GELIHAST_SCALE = 2.0
MUCKDWELLER_SCALE = 1.75                # CDI 11293 reads "small, not elite": raise if it looks like trash
LORGUS_SCALE = 1.0
KELRIS_SCALE = 1.2
SERRAKIS_SCALE = 1.3
AKUMAI_SCALE = 2.0
WATER_ORB_SCALE = 1.5                   # CDI 20782 (3.89 yd ball) at 1.5 for a 3 yd circle
VOID_GLOBULE_SCALE = 0.25               # CDI 15436 SlimeLesser blackpudding
ACID_GLOBULE_SCALE = 1.0                # CDI 358 / 360 (3.37 x 2.61 x 2.44 yd)
ROD_SCALE = 2.0                         # 5.7 yd upright: the 2.84 yd stock trident is small across the lake (VR)
NET_SCALE = 1.0
PUFFER_DISPLAY_SCALE = 0.3              # the display row's CreatureModelScale (information; the model is 8 yd long)
POOL_DISC_RADIUS = 4.8                  # the shipped disc displays are 9.6 yd quads: object scale = radius / 4.8


def disc_scale(radius_yards: float) -> float:
    """Object scale of a shipped 9.6 yd disc display (CDI 90830 water, 90927 void, ...) for a radius in yards."""
    return radius_yards / POOL_DISC_RADIUS


# --- Shipped (patch-M and the working copy) ---------------------------------------------------------------------------

SHIPPED_WATER_TORNADO = 94000           # Dire Maul water tornado State (4.1 x 4.5 x 5.9 yd at 1.2): Sarevess's Tornado
SHIPPED_FLOOD_WAVE = 94001              # Dire Maul flood wave State at 1.5
SHIPPED_GEYSER = 94002                  # Dire Maul geyser impact at 0.45
SHIPPED_SHADOW_DOTS = 94007             # Dire Maul shadow dots: Shadow Seep
SHIPPED_SHELL_BUBBLE = 94050            # Wailing Caverns shell bubble at 0.6
SHIPPED_ACID_CONE = 94052               # Wailing Caverns acidcloudbreath x2, 25 yd cone: Corrosive Blast
SHIPPED_DREAM_MIST_6 = 90558            # green fog 6 / 9 / 12 yd
SHIPPED_DREAM_MIST_9 = 90559
SHIPPED_DREAM_MIST_12 = 90560
SHIPPED_PLAGUE_CLOUD = 90561            # Scarlet Monastery plague cloud 8 yd
SHIPPED_GOO_AREA = 90342                # Deadmines goo 4 yd, persistent area (Aku'mai's puddles)
SHIPPED_GOO_STATE = 90343
SHIPPED_STRIKE = 90702                  # shipped lightning strike (Lorgus's call lightning)
SHIPPED_BIG_SHIELD = 90751              # shipped big lightning shield (Lorgus's Lightning Shield)
SHIPPED_GROUNDED = 90956                # shipped gray tint State (Grounded; Dark Protection)
SHIPPED_ARCING_GLOB = 90750             # Gnomeregan arcing goo glob (Corrosive Spit)
SHIPPED_SHADOW_POOL = 90601             # Blackrock Spire shadow quad State (void pool)
SHIPPED_SHADOW_PUDDLE = 90605
SHIPPED_GHOST_RED = 90901               # Zul'Gurub red / purple ghost auras (designer choice for shadow-wreathed)
SHIPPED_GHOST_PURPLE = 90902

SHIPPED_SPELL_VISUALS = (
    SHIPPED_WATER_TORNADO, SHIPPED_FLOOD_WAVE, SHIPPED_GEYSER, SHIPPED_SHADOW_DOTS, SHIPPED_SHELL_BUBBLE,
    SHIPPED_ACID_CONE, SHIPPED_DREAM_MIST_6, SHIPPED_DREAM_MIST_9, SHIPPED_DREAM_MIST_12, SHIPPED_PLAGUE_CLOUD,
    SHIPPED_GOO_AREA, SHIPPED_GOO_STATE, SHIPPED_STRIKE, SHIPPED_BIG_SHIELD, SHIPPED_GROUNDED, SHIPPED_ARCING_GLOB,
    SHIPPED_SHADOW_POOL, SHIPPED_SHADOW_PUDDLE, SHIPPED_GHOST_RED, SHIPPED_GHOST_PURPLE,
)
# Shipped creature displays.
SHIPPED_WATER_DISC_DISPLAY = 90830      # Zul'Farrak water disc (9.6 yd quad): flooded rocks, pools, decal fallback
SHIPPED_VOID_DISC_DISPLAY = 90927       # Zul'Gurub void disc: the dark pools
SHIPPED_TOTEM_EARTH_DISPLAY = 90878       # Uldaman totem clones
SHIPPED_TOTEM_AIR_DISPLAY = 90879         # air / windfury: the Stormcall look
SHIPPED_TOTEM_WATER_DISPLAY = 90880
SHIPPED_TOTEM_FIRE_DISPLAY = 90881
SHIPPED_CREATURE_DISPLAYS = (
    SHIPPED_WATER_DISC_DISPLAY, SHIPPED_VOID_DISC_DISPLAY, SHIPPED_TOTEM_EARTH_DISPLAY, SHIPPED_TOTEM_AIR_DISPLAY,
    SHIPPED_TOTEM_WATER_DISPLAY, SHIPPED_TOTEM_FIRE_DISPLAY,
)
SHIPPED_ROD_GODI = 90070                # Wailing Caverns thunderspine rod (a GO rod alternate)
SHIPPED_GAMEOBJECT_DISPLAYS = (SHIPPED_ROD_GODI,)

# The invisible stalker skins every kit helper wears (CDI 30844 is Valithria's, CDI 11686 the shared one).
DISPLAY_INVISIBLE_STALKER = 30844
DISPLAY_INVISIBLE_STALKER_ALT = 11686

# ===== BA Baron Aquanis (CDI 110 WaterElemental, scale 5, reach 15) =====

DISPLAY_BARON = 110
BA_FROSTBOLT = 13                       # Frostbolt 15043: missile and ice impact
BA_CHILLED = 675                        # Chilled 6136: the 3C3CFF tint State and frost armor impact
BA_SWELL = SV_SWELL_FLOOD               # the flood wave on a rock (a Circle or Line marker draws the edge)
BA_SWELL_ALT = SV_SWELL_FLOOD_FALLBACK
BA_SWELL_BURST = 8773                   # Geyser 37427's instant burst (+-7 yd, 13 yd tall): a one-shot alternate
BA_SURGE = SV_SURGE                     # Surge: a blue wave missile (never Crashing Wave 40100: green poison)
BA_SURGE_ALT = SV_SURGE_FALLBACK
BA_SPAT = SV_SPAT_SPLASH                # Spat Back: the splash at the flung player
BA_SPAT_ALT = SV_SPAT_SPLASH_FALLBACK
BA_SPAT_BUBBLE = SV_SPAT_BUBBLE         # a lasting water bubble: the heroic Waterlogged mark
BA_SPAT_BUBBLE_ALT = SV_SPAT_BUBBLE_FALLBACK
BA_CALM = SV_CALM_ROCK                  # the calm rock's garnish (the BM blue Soak disc is the marker)
BA_CALM_ALT = SV_CALM_ROCK_FALLBACK
DISPLAY_ROCK_FLOOD_DISC = SHIPPED_WATER_DISC_DISPLAY  # the flooded rock fill: the water disc, scale r / 4.8

# ===== GH Ghamoo-ra (CDI 5027 SeaTurtle red x3, Breath attachment 17, no cast poses) =====

DISPLAY_GHAMOORA = 5027
GH_SPOUT = SV_SPOUT                     # the jet: no stock alternate (8669 at stock size is WRONG); the K line wins
GH_BUBBLE_HEAD = 8399                   # the carrier's Water Bubble Head (a 1.4 yd bubble)
GH_PATCH = SV_PATCH_BUBBLE              # the 3 yd orb patch
GH_PATCH_ALT = SV_PATCH_BUBBLE_FALLBACK
DISPLAY_WATER_ORB = 20782               # Water Globule (WaterBubbleCreature, 3.89 yd ball) at WATER_ORB_SCALE
GH_GEYSER = SV_GEYSER                   # heroic geysers (a 4 yd radius)
GH_GEYSER_ALT = SV_GEYSER_FALLBACK
GH_SHELL = SV_SHELL                     # the shell bubble sized for an 18-20 yd turtle
GH_SHELL_ALT = SV_SHELL_FALLBACK

# ===== SA Lady Sarevess (CDI 4979 Siren x1.3) =====

DISPLAY_SAREVESS = 4979
SA_FROST_ARROW = 13                     # Frost Arrow 29502: the bolt (no stock standing arrow: the rod is the landing)
SA_FROST_ARROW_ALT = 558                # FrostShot missile
SA_CHILLED = 675
SA_FORKED = 944                         # Forked Lightning 8435: ShockLightning beam and chest impact
SA_BEAM = 8371                          # a rod stalker channeling at the other rod (Forked Lightning Tether)
SA_BEAM_ALT = 7565                      # Stalagg / Feugen chain
SA_BEAM_ALT_2 = 8088
SA_BEAM_ALT_3 = 9118
SA_BEAM_ALT_4 = 36                      # Chain Lightning
SA_TORNADO = SHIPPED_WATER_TORNADO      # Tornado 21990
SA_TORNADO_ALT = 805                    # Cyclone_State (+-3 yd, 6 yd tall)
DISPLAY_SAREVESS_ROD = DISPLAY_ROD      # the rod: the naga trident at ROD_SCALE
GODI_ROD_ALT = 8094                     # Saronite arrow (1.7 yd, green sparkles): a GO rod alternate
GODI_ROD_ALT_2 = 7218                   # orc arrow (0.9 yd)

# ===== GE Gelihast (CDI 1773 Murloc x2; Oracle CDI 3617 x1.3; Muckdweller CDI 11293 x1.75) =====

DISPLAY_GELIHAST = 1773
DISPLAY_ORACLE = 3617
DISPLAY_MUCKDWELLER = 11293
DISPLAY_MARCHER = 15394                 # Baby Murloc green (model info row exists); scale small
DISPLAY_MARCHER_ALT = 15398             # Baby Murloc white
DISPLAY_GELIHAST_NET = DISPLAY_NET      # the attackable net unit on the rooted player
DISPLAY_PUFFER_CARRIER = DISPLAY_PUFFER  # the Puffer Carrier's fish (the Ascension pufferfish, green)
DISPLAY_PUFFER_CARRIER_ALT = DISPLAY_PUFFER_RED
GE_NET = 683                            # Net 6533: the draped net State (a stock row Gnomeregan also uses)
GE_NET_THROW = 10362                    # Throw Net 66474: Net_Missile and the State
GE_SPEAR = 15424                        # Hurl Spear 71466: frostgiant spear missile and impact
GE_THROW_SPEAR = 11993                  # Throw Spear 43413: BRS-verified missile (SV 8855 is anim only)
GE_LEECH = 908                          # Leech Poison 8382: green tint, alpha 0.5
GE_BOLT = 173                           # Lightning Bolt 9532
GE_MENDING = 5939                       # Mending Tide: Riptide's look
GE_MENDING_ALT = 8852
GE_MENDING_ALT_2 = 58
GE_MENDING_ALT_3 = 135

# ===== LJ Lorgus Jett (CDI 12822 HumanMale ext 8830) =====

DISPLAY_LORGUS = 12822
LJ_SHIELD = SHIPPED_BIG_SHIELD          # Lightning Shield 324 (the big version)
LJ_SHIELD_ALT = 37                      # stock orbs on the Base
LJ_STATIC = 7867                        # Static: arcanepower State on the chest (Wailing Caverns uses it)
LJ_OVERLOAD = SV_OVERLOAD               # Overload: Lightning Nova at 0.5 (about an 8 yd ring)
LJ_OVERLOAD_ALT = SV_OVERLOAD_FALLBACK
LJ_STRIKE = SHIPPED_STRIKE              # call lightning
LJ_GROUNDED = SHIPPED_GROUNDED          # Grounded: the gray tint State
LJ_GROUNDING = 319                      # Grounding Totem 8177: animation only, pair it with a totem display
DISPLAY_STORMCALL_TOTEM = SHIPPED_TOTEM_AIR_DISPLAY
DISPLAY_GROUNDING_TOTEM = SHIPPED_TOTEM_EARTH_DISPLAY    # D5: reads apart from the Stormcall's air look
DISPLAY_GROUNDING_TOTEM_ALT = 4590      # stock air totem (Grounding / Windfury / Sentry)

# ===== KE Twilight Lord Kelris (CDI 4939 OrcMale ext 3165 x1.2) =====

DISPLAY_KELRIS = 4939
KE_MIND_BLAST = 3057
KE_DREAM_GHOST = 14991                  # Dreaming 219440: the ghost look (Wailing Caverns kit)
KE_WAKE = 58                            # Wake 219444: the heal flash (never SV 12437 or SV 10713)
KE_LIGHT = 7402                         # the Waking Light pillar: Moonbeam State on a stalker
KE_DREAM_CLOUD = 15011
KE_NIGHTMARE_CLOUD = 15199              # a ground shimmer: RISKY, the add display is the fallback
DISPLAY_WAKING_NIGHTMARE = 20594        # WispRed Fragment: the Waking Nightmare add and the drifters
DISPLAY_NIGHTMARE_SHADE_ALT = 10553
GODI_FIRE_BRAZIER = 524                 # Fires of Aku'mai braziers 21118-21121 (BFD_NagaBrazier, 0.65 x 0.64 x 0.26 yd)
GODI_PORTAL = 460                       # portal 21117 (BFD_BRASSDOORS, it is a door)
GODI_LIGHT_SMALL = 426                  # BFD wisp lights: the light doodads
GODI_LIGHT_MEDIUM = 427
GODI_LIGHT_LARGE = 428
GODI_RELIQUARY = 6419                   # the Twilight Reliquary: TwilightTabletLower (4.4 x 2.6 x 3.2 yd), ruling #28 A
GODI_RELIQUARY_ALT = 6420               # TwilightTabletUpper

# ===== SE Old Serra'kis (CDI 1816 Threshadon x1.3; Frenzied Threshfin CDI 2836) =====

DISPLAY_SERRAKIS = 1816
DISPLAY_THRESHFIN = 2836
SE_CHARGE = 867                         # Thresher's Rush: the stock charge trail (never 3783 or 8750)
SE_BLEED = 376                          # the lasting bleed: BloodyExplosion chest State (never the one-shot 372)
SE_BREATH_AURA = 8399                   # the pool breath aura: a head bubble (never 7178 or 11789)
SE_MURK = SV_MURK                       # Into the Murk: the ink-dark fog
SE_MURK_ALT = SV_MURK_FALLBACK

# ===== AK Aku'mai (CDI 2837 Hydra silver x2, Breath attachment 17) =====

DISPLAY_AKUMAI = 2837
AK_BLAST = SHIPPED_ACID_CONE            # Corrosive Blast: the 25 yd acid cone (never SV 2619)
AK_CORROSION = 835                      # Corrosion: GooBolt, DeathCoil impact and the green tint State
AK_SPIT = SHIPPED_ARCING_GLOB           # Corrosive Spit: the arcing goo glob
AK_PUDDLE = SHIPPED_GOO_AREA            # the acid puddle, persistent area form
AK_PUDDLE_STATE = SHIPPED_GOO_STATE
AK_FOG = SHIPPED_DREAM_MIST_9           # Poison Cloud 3815 (never SV 139): the 6 / 9 / 12 yd fogs and the plague cloud
AK_CLOUD = SHIPPED_PLAGUE_CLOUD
DISPLAY_POOL_DISC = SHIPPED_WATER_DISC_DISPLAY  # the cleansing pool disc, shrunk in 8 steps (scale r / 4.8)
AK_SEEP = SHIPPED_SHADOW_DOTS           # Shadow Seep: the shadow corruption dots
DISPLAY_ACID_GLOBULE = 358              # Slime green (3.37 x 2.61 x 2.44 yd, model info 0.599 / 1.25)
DISPLAY_ACID_GLOBULE_ALT = 360          # black pudding

# ===== VO The Void (Aku'mai's hard mode, heroic only) =====

DISPLAY_VOID_GLOBULE = 15436            # SlimeLesser blackpudding at VOID_GLOBULE_SCALE
DISPLAY_VOID_GLOBULE_ALT = 360          # at 0.5
DISPLAY_VOIDSPAWN = 18366               # VoidWalker_Outland x2.0 (the stock Voidspawn 17981's display)
VO_BLAST = 7547                         # Void Blast 27812: Shadow_Fissure_Base InstantArea x2.25
VO_POOL = SHIPPED_SHADOW_POOL           # the dark pool State on the quad
VO_POOL_ALT = SHIPPED_SHADOW_PUDDLE
DISPLAY_DARK_POOL_DISC = SHIPPED_VOID_DISC_DISPLAY  # the dark pool disc (9.6 yd quad)
VO_PROTECTION = SHIPPED_GROUNDED        # Dark Protection / shadow-wreathed: the gray shroud
VO_PROTECTION_ALT = SHIPPED_GHOST_RED
VO_PROTECTION_ALT_2 = SHIPPED_GHOST_PURPLE
VO_SEEP = SHIPPED_SHADOW_DOTS

# ===== Quest NPCs =====

DISPLAY_SHAMAN = 20004                  # the entrance Earthen Ring shaman: Earthmender Torlok (model info 0.372 / 1.5)
DISPLAY_SHAMAN_ALT = 3848               # Luma Skymother (Tauren, 0.8725 / 3.75)
DISPLAY_SHAMAN_ALT_2 = 23129
DISPLAY_SHAMAN_ALT_3 = 23130
DISPLAY_MORRIDUNE = 5465                # dwarf male ext 3620 (faction 80 -> 35 is a data edit, not a visual)

# Boss-code names (SpellVisual ids), their WP and the owners of every display / GO name.
BOSS_CODES = {
    "BA": "Baron", "GH": "Ghamoo-ra", "SA": "Sarevess", "GE": "Gelihast", "LJ": "Lorgus", "KE": "Kelris",
    "SE": "Serra'kis", "AK": "Aku'mai", "VO": "The Void",
}
ALL_BOSSES = tuple(BOSS_CODES.values())
QUEST_OWNER = "Quests"
ALL_OWNERS = (*ALL_BOSSES, QUEST_OWNER)
# Names under a boss prefix that are not SpellVisual ids (a display, a GODI or a function alias): none yet. A boss-code
# int constant that names a display must start with DISPLAY_ / GODI_ instead.
NOT_SPELL_VISUAL_NAMES = frozenset()

# Which boss WP wires each DISPLAY_ / GODI_ / SHIPPED_ / SV_ name (a boss-code name belongs to its prefix's boss).
_OWNED = (
    ("Baron", "DISPLAY_BARON", "SV_SWELL_FLOOD", "SV_SURGE", "SV_SPAT_SPLASH", "SV_SPAT_BUBBLE", "SV_CALM_ROCK",
     "SHIPPED_FLOOD_WAVE", "SHIPPED_WATER_DISC_DISPLAY", "DISPLAY_ROCK_FLOOD_DISC"),
    ("Ghamoo-ra", "DISPLAY_GHAMOORA", "DISPLAY_WATER_ORB", "SV_SPOUT", "SV_PATCH_BUBBLE", "SV_GEYSER", "SV_SHELL",
     "SHIPPED_GEYSER", "SHIPPED_SHELL_BUBBLE"),
    ("Sarevess", "DISPLAY_SAREVESS", "DISPLAY_SAREVESS_ROD", "DISPLAY_ROD", "SHIPPED_WATER_TORNADO", "GODI_ROD_ALT",
     "GODI_ROD_ALT_2", "SHIPPED_ROD_GODI"),
    ("Gelihast", "DISPLAY_GELIHAST", "DISPLAY_ORACLE", "DISPLAY_MUCKDWELLER", "DISPLAY_MARCHER", "DISPLAY_MARCHER_ALT",
     "DISPLAY_GELIHAST_NET", "DISPLAY_NET", "DISPLAY_PUFFER_CARRIER", "DISPLAY_PUFFER_CARRIER_ALT", "DISPLAY_PUFFER",
     "DISPLAY_PUFFER_RED"),
    ("Lorgus", "DISPLAY_LORGUS", "DISPLAY_STORMCALL_TOTEM", "DISPLAY_GROUNDING_TOTEM", "DISPLAY_GROUNDING_TOTEM_ALT",
     "SV_OVERLOAD", "SHIPPED_STRIKE", "SHIPPED_BIG_SHIELD", "SHIPPED_GROUNDED", "SHIPPED_TOTEM_AIR_DISPLAY",
     "SHIPPED_TOTEM_EARTH_DISPLAY", "SHIPPED_TOTEM_WATER_DISPLAY", "SHIPPED_TOTEM_FIRE_DISPLAY"),
    ("Kelris", "DISPLAY_KELRIS", "DISPLAY_WAKING_NIGHTMARE", "DISPLAY_NIGHTMARE_SHADE_ALT", "GODI_FIRE_BRAZIER",
     "GODI_PORTAL", "GODI_LIGHT_SMALL", "GODI_LIGHT_MEDIUM", "GODI_LIGHT_LARGE", "GODI_RELIQUARY",
     "GODI_RELIQUARY_ALT"),
    ("Serra'kis", "DISPLAY_SERRAKIS", "DISPLAY_THRESHFIN", "SV_MURK"),
    ("Aku'mai", "DISPLAY_AKUMAI", "DISPLAY_ACID_GLOBULE", "DISPLAY_ACID_GLOBULE_ALT", "SHIPPED_ACID_CONE",
     "SHIPPED_ARCING_GLOB", "SHIPPED_GOO_AREA", "SHIPPED_GOO_STATE", "SHIPPED_DREAM_MIST_6", "SHIPPED_DREAM_MIST_9",
     "SHIPPED_DREAM_MIST_12", "SHIPPED_PLAGUE_CLOUD", "SHIPPED_SHADOW_DOTS", "SHIPPED_WATER_DISC_DISPLAY",
     "DISPLAY_POOL_DISC"),
    ("The Void", "DISPLAY_VOID_GLOBULE", "DISPLAY_VOID_GLOBULE_ALT", "DISPLAY_VOIDSPAWN", "SHIPPED_SHADOW_POOL",
     "SHIPPED_SHADOW_PUDDLE", "SHIPPED_VOID_DISC_DISPLAY", "SHIPPED_GHOST_RED", "SHIPPED_GHOST_PURPLE",
     "SHIPPED_SHADOW_DOTS", "SHIPPED_GROUNDED", "DISPLAY_DARK_POOL_DISC",
     "SV_MURK"),                                # Void Cloud 221487 and Reliquary's Rite 221495 wear Serra'kis's murk
    (QUEST_OWNER, "DISPLAY_SHAMAN", "DISPLAY_SHAMAN_ALT", "DISPLAY_SHAMAN_ALT_2", "DISPLAY_SHAMAN_ALT_3",
     "DISPLAY_MORRIDUNE"),
)


def _build_owners() -> dict[str, tuple[str, ...]]:
    owners: dict[str, list[str]] = {}
    for boss, *names in _OWNED:
        for name in names:
            if boss not in owners.setdefault(name, []):
                owners[name].append(boss)
    return {name: tuple(bosses) for name, bosses in owners.items()}


OWNERS = _build_owners()
# The stalker skins every kit helper wears: every boss with a kit helper asks for them.
OWNERS["DISPLAY_INVISIBLE_STALKER"] = ALL_OWNERS
OWNERS["DISPLAY_INVISIBLE_STALKER_ALT"] = ALL_OWNERS
_BOSS_PREFIXES = tuple(f"{code}_" for code in BOSS_CODES)


def owners_of(name: str) -> tuple[str, ...]:
    """The WPs that wire a constant (a boss-code name has its prefix's boss; the rest are in OWNERS)."""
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
    {value for name, value in globals().items() if name.startswith("DISPLAY_") and type(value) is int}
    - _NOT_STOCK_DISPLAYS))
# The GO alternates are stock displays too (they are checked for existence like the primaries); the shipped rod is
# checked as shipped.
STOCK_GAMEOBJECT_DISPLAYS = tuple(sorted(
    {value for name, value in globals().items() if name.startswith("GODI_") and type(value) is int}
    - set(MINTED_GAMEOBJECT_DISPLAYS)))
