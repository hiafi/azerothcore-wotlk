"""
T1 world bosses build, WP V: the visual ids the Azuregos and Lord Kazzak files use, one place (not loaded on its own:
the leading underscore keeps the package loader from treating it as a declaration file; boss files import it with
`from ._visuals import ...`, like `_common.py` and uldaman/_visuals.py). A boss WP asks for a change in its report;
nobody else edits this file.

Source: .agents/plans/world-bosses-t1-build/world-bosses-t1-build.VISUALS-REPORT.md ("Per-boss id list", Part 2) and
handoff s3.10 with the user rulings of handoff s10 (s7 all ruled as recommended: #23 A the Ascension violet nova for the
Implosion cast and the Arcane glow, #24 A the VISUALS top picks, no purple wisp row). Ids, kits, mesh bounds and
textures were read, nothing was rendered, so every look is unconfirmed until seen in game.

Five kinds of constant:

- MINTED (client patch-M, by apps/dbc-tools/patch_world_bosses_vfx_models.py): `SV_*` (90850-90857). They must equal
  the patch script's constants (lib/test_world_bosses_t1_vfx.py pins it), all inside the reserved block of ids.yaml
  `world_bosses_t1` (90850-90899, SpellVisual = Kit = EffectName numbers). Ruling #24 A mints no creature display
  (CDI/CMD 90900-90919 stay spare; the death shade is the stock wisp 1825 at a smaller scale).
- SHIPPED (already in patch-M or the working copy: Uldaman, Zul'Farrak, Blackrock): nothing ships for them. Names start
  with `SHIPPED_`.
- STOCK: ids that already exist in the 3.3.5 client. Nothing ships and no id is minted.
- TELEGRAPH MARKERS (kit displays 91000-93999: the BM cones, discs, rings, the 0.20 donut step) are not named here: the
  boss files use the mod-boss-mechanics registry kinds and `Color(...)`, never a display id.
- BOSS-CODE names: AZ Azuregos, KZ Lord Kazzak.

Prefixes tell the table of an id: `SV_` / `SHIPPED_` / `AZ_` / `KZ_` are SpellVisual ids, `DISPLAY_` creature displays.
A few boss-code names hold something that is NOT a SpellVisual id (a creature display, a spell icon, a scale): see
`NOT_SPELL_VISUAL_NAMES`; the derived tuples skip them. `*_ALT` / `*_FALLBACK` names are the VR alternates (one-constant
swaps if the playtest rejects the pick). Every minted row has a stock or shipped fallback.

Ids that must NOT be wired are listed in the test (WRONG_*): Manastorm SV 10386 as a registry Zone (it draws only for an
effect-27 dynamic-object spell) and Immolation S 19483 (SpellVisual 0).

How to wire a SpellVisual: put the id in the custom spell's `SpellVisualID_1`. A STATE look plays on every unit that
carries the aura. An impact kit plays once, so a lasting effect re-casts it or uses a lasting twin.

Discs: `disc_scale(radius)` is the creature (object) scale of a family disc for a radius in yards (scale = radius / 4.8:
the Ascension quad is 9.6 yd across at 1.0). The marker rings are the truth; every particle scale is a first guess.
"""

# --- Marker colors by floor (VR; BM color words of mod-boss-mechanics README "Colors") ---------------------------

AZ_CONE_COLOR = "blue"          # Frost Breath cone
AZ_NOVA_COLOR = "red"           # Flame Nova
AZ_IMPLOSION_COLOR = "purple"   # Arcane Implosion donut
AZ_STORM_COLOR = "teal"         # Manastorm
AZ_BOMB_COLOR = "red"           # Flame Bomb rings
KZ_MARK_COLOR = "red"           # Mark of Kazzak rings
KZ_BRAND_COLOR = "blue"         # Makers-style Brand discs
KZ_RIFT_COLOR = "orange"        # rifts and Immolation
KZ_IMMOLATION_COLOR = "orange"
# Never teal or white at Kazzak, never black (VR "Marker colors by floor").
KZ_FORBIDDEN_COLORS = ("teal", "white", "black")

# --- Minted (patch-M) -------------------------------------------------------------------------------------------------

# SpellVisual ids (SpellVisual = Kit = EffectName number where they have them; the patch script has the rows).
SV_FROST_GLOW = 90850           # State: Ice_Precast_High_Hand on both hands + Ice_Precast_Uber_Head, no tint
SV_FIRE_GLOW = 90851            # State: Fire_Precast_Hand on both hands + FireNova_State on the base, no tint
SV_ARCANE_GLOW = 90852          # State: Magic_PreCast_Hand on both hands + the violet nova (Ascension) on the base
SV_IMPLOSION_CAST = 90853       # copy of SV 965 (the Vacuum dome) whose cast base is the violet nova (Ascension)
SV_SIPHONED_SOUL = 90854        # State: a state-only copy of kit 949 (soul funnel chest, tint 0xBA2CBA)
SV_FEL_RIFT_GROUND = 90855      # State on the base: Fel_FlameCircleEffect at a tuned scale
SV_FROST_BREATH_SLOW = 90856    # State only: SV 675's head state (Ice_Precast_Uber_Head); no cast or impact kit
SV_INFERNO_VISUAL = 90857       # copy of SV 4859 without the hand kits and the StunSwirl State (visual-only Inferno)
MINTED_SPELL_VISUALS = (
    SV_FROST_GLOW, SV_FIRE_GLOW, SV_ARCANE_GLOW, SV_IMPLOSION_CAST, SV_SIPHONED_SOUL, SV_FEL_RIFT_GROUND,
    SV_FROST_BREATH_SLOW, SV_INFERNO_VISUAL,
)

# Their stock or shipped fallbacks (what a boss uses if the playtest rejects the minted look).
SV_FROST_GLOW_FALLBACK = 6589        # Glowy Blue (tint 0x2D32FF)
SV_FIRE_GLOW_FALLBACK = 6539         # Glowy Red (alternate 6591 Glowy Orange)
SV_FIRE_GLOW_ALT = 6591
SV_ARCANE_GLOW_FALLBACK = 90804      # Uldaman Arcane Infusion glow (hands plus tint 0xB060FF) (shipped)
SV_IMPLOSION_CAST_FALLBACK = 965     # the stock blue Vacuum dome
SV_SIPHONED_SOUL_FALLBACK = 12656    # Soul Funnel (alternate 751)
SV_SIPHONED_SOUL_ALT = 751
SV_FEL_RIFT_GROUND_FALLBACK = 10491  # the rift portal alone
SV_FROST_BREATH_SLOW_FALLBACK = 5940
SV_INFERNO_VISUAL_FALLBACK = 4859

DISC_QUAD_RADIUS = 4.8          # the family discs are 9.6 yd quads at creature scale 1.0 (VR: 4 vertices, 9.6 x 9.6)


def disc_scale(radius_yards: float) -> float:
    """Creature scale of a family disc for a radius in yards (scale = radius / 4.8)."""
    return radius_yards / DISC_QUAD_RADIUS


# --- Shipped (patch-M and the working copy) ---------------------------------------------------------------------------

SHIPPED_ARCANE_GLOW_ULDAMAN = 90804     # Uldaman Arcane Infusion glow (the Arcane glow's fallback)
SHIPPED_BRAND_RING = 90613              # Odyn blue ring pair (Kazzak's Brand discs)
SHIPPED_BRAND_RING_ALT = 90657          # Odyn purple ring
SHIPPED_DISC_FROST = 90831              # Zul'Farrak frost disc (creature display; the Manastorm ground, scale 8 / 4.8)
SHIPPED_DISC_ARCANE = 90871             # Uldaman arcane disc (creature display; the Implosion safe center)
SHIPPED_DISC_FIRE = 90874               # Uldaman fire disc (creature display; the Nova, the rift ground)

SHIPPED_SPELL_VISUALS = (SHIPPED_ARCANE_GLOW_ULDAMAN, SHIPPED_BRAND_RING, SHIPPED_BRAND_RING_ALT)
SHIPPED_CREATURE_DISPLAYS = (SHIPPED_DISC_FROST, SHIPPED_DISC_ARCANE, SHIPPED_DISC_FIRE)

# ===== Azuregos =====

DISPLAY_AZUREGOS = 11460                # DragonAzurgoz.mdx at CDI scale 1.75
AZ_VACUUM = 965                         # Magic Vacuum: the blue arcane dome (ALT none)
AZ_LAND_FLASH = 9343                    # the landing flash
AZ_LAND_FLASH_ALT = 4490
AZ_FROST_BREATH = 5940                  # Frost Breath
AZ_FROST_BREATH_ALT = SV_FROST_BREATH_SLOW
AZ_FLAME_NOVA = 14908
AZ_FLAME_NOVA_ALT = 6899
AZ_IMPLOSION = SV_IMPLOSION_CAST        # the violet nova cast (ruling #23 A)
AZ_IMPLOSION_ALT = 965
AZ_BACKLASH = 8808                      # Arcane Explosion: rune build-up, then a wave about 44 yd across at his scale
AZ_BACKLASH_ALT = 8796
AZ_REFLECTION = 6379                    # the untinted glow on all five points
AZ_MANASTORM = 10386                    # ONLY on an effect-27 (dynamic object) spell: never as a registry Zone
AZ_STORM_DISC = SHIPPED_DISC_FROST      # creature display under each storm, scale 1.67 (8 yd)
AZ_CHILL = 5939
AZ_FREEZE = 6778
AZ_BOMB_FUSE = 11840
AZ_BOMB_BURST = 5679
AZ_BLAST = 268
AZ_CHARGE = 4370                        # optional Arcane Charge aura
AZ_MARK_OF_FROST = 6778
AZ_CLEAVE = 5500
AZ_GLOW_FROST = 6589                    # Glowy Blue (top pick, ruling #24 A)
AZ_GLOW_FROST_ALT = SV_FROST_GLOW
AZ_GLOW_FIRE = SV_FIRE_GLOW
AZ_GLOW_FIRE_ALT = 6539
AZ_GLOW_FIRE_ALT_2 = 6591
AZ_GLOW_ARCANE = SV_ARCANE_GLOW
AZ_GLOW_ARCANE_ALT = SHIPPED_ARCANE_GLOW_ULDAMAN
AZ_DISC_FIRE = SHIPPED_DISC_FIRE        # creature display, scale 3.1 under the Nova
AZ_DISC_ARCANE = SHIPPED_DISC_ARCANE    # scale 2.1 under the Implosion's safe center
AZ_DISC_FROST = SHIPPED_DISC_FROST
AZ_ICON_MANA_SIPHON = 548               # SpellIcon Spell_Shadow_SiphonMana (the Manastorm meter)
AZ_ICON_MANA_RECHARGE = 36              # SpellIcon Spell_Frost_ManaRecharge

# ===== Lord Kazzak =====

DISPLAY_KAZZAK = 12449                  # LordKezzak.mdx at CDI scale 1.5
KZ_CLOCK = 8349                         # Doom Clock: the fel base (S 35596)
KZ_CLOCK_ALT = 10150
KZ_CLOCK_ICON = 1784                    # the pocket-watch SpellIcon
KZ_MARK_FUSE = 561
KZ_MARK_BURST = 5919
KZ_MARK_BURST_ALT = 1463
KZ_TWISTED = 5922
KZ_TWISTED_END = 5921
KZ_CAPTURE_STREAK = 9253
KZ_CAPTURE_HEAL = 5899
KZ_CAPTURE_ALT = 10999
KZ_BRAND_RING = SHIPPED_BRAND_RING
KZ_BRAND_RING_ALT = SHIPPED_BRAND_RING_ALT
KZ_BRAND_BURST = 5679
KZ_SIPHONED = SV_SIPHONED_SOUL
KZ_SIPHONED_ALT = 12656
KZ_SIPHONED_ALT_2 = 751
KZ_HARVEST_TEAR = 12656
KZ_HARVEST_TEAR_ALT = 751
DISPLAY_SHADE = 1825                    # the stock wisp at creature scale 2.0 (ruling #24 A: no purple row)
DISPLAY_SHADE_ALT = 24465               # the green wisp (needs a creature_model_info row; not minted)
SHADE_SCALE = 2.0
DEATH_SHADE_SCALE = 1.5                 # the death shade: the same wisp at x1.5
KZ_SHADE_ARRIVE = 4490
KZ_RIFT = 10491                         # the Sunwell fel portal on a stalker (CDI 11686) at creature scale 0.35
KZ_RIFT_ALT = 12773
KZ_RIFT_GROUND = SV_FEL_RIFT_GROUND
DISPLAY_RIFT_STALKER = 11686
RIFT_SCALE = 0.35
KZ_INFERNO = 4859                       # the meteor, 2.5 s before landing
KZ_INFERNO_ALT = SV_INFERNO_VISUAL
DISPLAY_INFERNAL = 7029                 # the Stratholme Infernal at scale 2.0
DISPLAY_INFERNAL_ALT = 169
KZ_IMMOLATION = 8313                    # the flame ring (S 19483 has SpellVisual 0: WRONG)
KZ_VOID_BOLT = 758
KZ_VOLLEY = 2318
KZ_THUNDERCLAP = 145
KZ_FRENZY = 47
KZ_CLEAVE = 219
KZ_DISC_RIFT = SHIPPED_DISC_FIRE        # the rift ground disc (creature display), scale 8 / 4.8

# Boss-code names that are NOT SpellVisual ids (creature displays, spell icons, scales, colors).
NOT_SPELL_VISUAL_NAMES = frozenset({
    "AZ_STORM_DISC", "AZ_DISC_FIRE", "AZ_DISC_ARCANE", "AZ_DISC_FROST", "AZ_ICON_MANA_SIPHON",
    "AZ_ICON_MANA_RECHARGE", "KZ_CLOCK_ICON", "KZ_DISC_RIFT",
    "AZ_CONE_COLOR", "AZ_NOVA_COLOR", "AZ_IMPLOSION_COLOR", "AZ_STORM_COLOR", "AZ_BOMB_COLOR", "KZ_MARK_COLOR",
    "KZ_BRAND_COLOR", "KZ_RIFT_COLOR", "KZ_IMMOLATION_COLOR", "KZ_FORBIDDEN_COLORS",
})

# Stock ids the patch script's --dry-run confirms exist in the working copy.
STOCK_SPELL_VISUALS = (
    965, 9343, 4490, 5940, 14908, 6899, 8808, 8796, 6379, 10386, 5939, 6778, 11840, 5679, 268, 4370, 5500, 6589, 6539,
    6591, 8349, 10150, 561, 5919, 1463, 5922, 5921, 9253, 5899, 10999, 12656, 751, 10491, 12773, 4859, 8313, 758, 2318,
    145, 47, 219, 675,
)
STOCK_CREATURE_DISPLAYS = (DISPLAY_AZUREGOS, DISPLAY_KAZZAK, DISPLAY_SHADE, DISPLAY_SHADE_ALT, DISPLAY_RIFT_STALKER,
                           DISPLAY_INFERNAL, DISPLAY_INFERNAL_ALT)
