"""
Razorfen Kraul build, WP V: the visual ids the encounter files use, one place (not loaded on its own: the leading
underscore keeps the package loader from treating it as a declaration file; boss files import it with
`from ._visuals import ...`, like `_common.py` and wailing_caverns/_visuals.py). A boss WP asks for a change in its
report; nobody else edits this file.

Source: .agents/plans/razorfen-kraul-build/razorfen-kraul-build.VISUALS-REPORT.md (Part 1 per boss, Part 2 new rows,
the per-boss id list) and handoff s3.10 with the user rulings of s7.4 / s10:

- #26 A: VR's top picks. Four required copy rows (SV 94080-94083), every other look stock or shipped, the WRONG looks
  never wired, the optional rows 94084-94092 NOT minted (the shipped fallbacks stand), no Ascension files (CDI / CMD
  90995-90999 unused).
- #27 A: the risen crone is CDI 6120 (the caster zombie quilboar, Charlga's own body zombified). Its model info row is
  0 / 0 today: the hard mode's SQL owner adds `creature_model_info` 6120 = radius 0.49, reach 2.1, gender 1
  (CRONE_MODEL_RADIUS, CRONE_MODEL_REACH below). CDI 6124 is the `_ALT` (no SQL).

Ids, kits, mesh bounds and textures were read, nothing was rendered, so every look is unconfirmed until seen in game.

Kinds of constant (as wailing_caverns/_visuals.py):

- MINTED (client patch-M, by apps/dbc-tools/patch_razorfen_kraul_vfx_models.py): `SV_*` (94080-94083). They must equal
  the patch script's constants (lib/test_razorfen_kraul_vfx.py pins it), all inside the reserved block of ids.yaml
  `razorfen_kraul`. Every minted row has a stock `*_FALLBACK`.
- SHIPPED (already in patch-M or the working copy: earlier builds): `SHIPPED_*`.
- STOCK: ids that already exist in the 3.3.5 client. Nothing ships.
- TELEGRAPH MARKERS (kit displays 91000-93999) are not named here: the boss files use the mod-boss-mechanics registry
  kinds and `Color(...)`.
- BOSS-CODE names (the spec's mechanic id prefixes): RO Roogug, JA Jargba, AG Aggem, RA Ramtusk, HA Halmgar, AT
  Agathelos, BH Blind Hunter, CH Charlga (and Our New Allies, which wears her looks), TB The Tainted Blood.

Prefixes tell the table of an id: `SV_` / `SHIPPED_` / `<boss code>_` are SpellVisual ids, `DISPLAY_` creature
displays, `GODI_` gameobject displays, `EMOTE_`, `CREATURE_` and `STAND_` none of them. Floats are scales and never
ids. `*_ALT` / `*_ALT_2` are the VR alternates (one-constant swaps if the playtest rejects the pick).

Looks that must NOT be wired (handoff s3.10 "never wired", VR flags; the test pins them): SV 14859 as a pool (it is
the vial's fallback only: one lab bottle and one puff, nothing lasts); SV 7139 as the Pour (a lit torch with a fire
burst); SV 1483 as the Belch (reaches 104 yd); SV 6801 or SV 4363 as a banner (hands and a throw pose only; SV 4363 is
`RA_PLANT`, the planter's hands, never the banner); SV 519 as a charge or at a target (a roar and a Taunt glyph; it is
`AG_WINDUP`, cast on the boar itself); SV 862 as the Spear Throw (a Blinding Shot arrow); SV 121 and SV 201 as lasting
states (one-shots). CDI 6123, 6118 and 6119 (model info 0 / 0) are never a creature display without a model info row.

SCALES (read before wiring a display): `Unit::SetDisplayId(id, scale)` sets the OBJECT scale and the client multiplies
it by the display row's own CreatureModelScale. `creature_model_info` radius and reach are the values AT OBJECT SCALE 1
and the core multiplies them by the object scale.
"""

# --- Colors -----------------------------------------------------------------------------------------------------------

# BM marker colors (mod-boss-mechanics README "Colors"). The Kraul caves are dark, so additive markers should read; the
# unlit slick (amber ground) never shares a color with the lit fill (VR flag 12). The playtest confirms these.
MARKER_DEFAULT = "red"                  # what hurts: lit slick, lane, cone, stain, splash, spin, flare
MARKER_GET_IN = "blue"                  # get-in: Gore, Tusk Sweep, banner Soak, Reclaim, pools
MARKER_LINGERING = "yellow"             # a lingering harmless zone: the Earthbind slow area and the unlit slick
# (DungeonKit::PuddleField always draws its zone marker; D1 designer question 1 asks whether the slick keeps it)
BM_COLORS = ("red", "yellow", "blue", "purple", "orange", "green", "teal", "white", "black")

# --- Minted (patch-M) -------------------------------------------------------------------------------------------------

# SpellVisual ids. The patch script has the rows.
SV_PHLOGISTON_VIAL = 94080      # missile: a copy of SV 14859 with the ORANGE bottle (EN 6042), anim 53, no puff
SV_SLICK_AREA = 94081           # PersistentAreaKit: goo_flow_stateyellow at scale 0.2092 (a 5 yd radius)
SV_SLICK_STATE = 94082          # StateKit: the same quad on a stalker's base
SV_BELCH_20 = 94083             # a copy of SV 10940 with FlameBreath at scale 1.6 (the 20 yd belch), anim 53
MINTED_SPELL_VISUALS = (SV_PHLOGISTON_VIAL, SV_SLICK_AREA, SV_SLICK_STATE, SV_BELCH_20)
MINTED_GAMEOBJECT_DISPLAYS = ()  # ruling #26 A: nothing minted (stock GODI only)
MINTED_CREATURE_DISPLAYS = ()   # ruling #26 A: nothing minted (CDI / CMD 90995-90999 unused)

# Their fallbacks (what a boss uses if the playtest rejects the minted look).
SV_PHLOGISTON_VIAL_FALLBACK = 14859     # the green bottle plus a puff (one-shot: the slick is then SV_SLICK_*_FALLBACK)
SV_SLICK_AREA_FALLBACK = 90342          # Deadmines' green goo at 4 yd, persistent area form
SV_SLICK_STATE_FALLBACK = 90343         # Deadmines' green goo at 4 yd, State form
SV_BELCH_20_FALLBACK = 10940            # the stock 6 yd puff under the BM cone, which is the truth

# Scale hints set on the creature or object, not in the DBC (floats on purpose: not ids).
SLICK_SCALE = 0.2092                    # information: the patch script's own SVEN scale
BELCH_SCALE = 1.6
BANNER_SCALE = 0.4                      # DisplayScale of the planted banner (CDI 14542 is 5.9 x 5.9 x 12.4 yd at 1.0)
ABOMINATION_SCALE = 1.4                 # DisplayScale of the Plagued Abomination (CDI 11384)
POOL_QUAD_RADIUS = 6.5                  # the blood quad (CDI 90980) is assumed to fill a 6.5 yd radius at scale 1
CRONE_MODEL_RADIUS = 0.49               # creature_model_info UPDATE for CDI 6120 (Charlga's 4642 values)
CRONE_MODEL_REACH = 2.1
CRONE_MODEL_GENDER = 1


def pool_scale(radius_yards: float) -> float:
    """Object scale of the blood quad (CDI 90980) for a pool or stain of a radius in yards (VR: scale r / 6.5)."""
    return radius_yards / POOL_QUAD_RADIUS


# --- Shipped (patch-M and the working copy) ---------------------------------------------------------------------------

SHIPPED_FLAMEZONE_6 = 90900             # Zul'Gurub flamezone State, "6 yd" (Roogug's burning pool; ALT 90508, 8 yd)
SHIPPED_FLAMEZONE_8 = 90508             # Deadmines flamezone State, 8 yd
SHIPPED_HEAD_CURSE = 90506              # Stratholme head State (a debuff mark: Left for Dead, Lost, Tainted)
SHIPPED_PLAGUE_RED = 90554              # Scarlet Monastery red plague State on the body (Stolen Body)
SHIPPED_SHADOW_POOL = 90601             # Blackrock Spire shadow quad State (the tainted pool)
SHIPPED_SHADOW_PUDDLE = 90605           # Blackrock Spire shadow quad State (the tainted puddle)
SHIPPED_PLAGUE_CLOUD = 90561            # Scarlet Monastery 8 yd plague cloud (Plagued Abomination)
SHIPPED_GOO_AREA = 90342                # Deadmines goo 4 yd, persistent area (Charlga's Plague Bolt patch)
SHIPPED_GOO_STATE = 90343               # Deadmines goo 4 yd, State
SHIPPED_SHADOW_DOTS = 94007             # Dire Maul shadow dots (Marks of the Dead, Rot)
SHIPPED_GROUND_SLAM = 94051             # Wailing Caverns' Ground Slam copy (anim 53 precast; Halmgar's slam)
# Shipped creature displays.
SHIPPED_BLOOD_QUAD_DISPLAY = 90980      # Dire Maul's blood quad (mesh 10 x 10 yd): pools and stains, scale r / 6.5
SHIPPED_VOID_DISC_DISPLAY = 90927       # Zul'Gurub void disc (9.6 yd quad): the tainted pool alternate
SHIPPED_TOTEM_DISPLAY = 90878           # Uldaman totem (Halmgar's totem alternate; 90878 to 90881 exist)

SHIPPED_SPELL_VISUALS = (
    SHIPPED_FLAMEZONE_6, SHIPPED_FLAMEZONE_8, SHIPPED_HEAD_CURSE, SHIPPED_PLAGUE_RED, SHIPPED_SHADOW_POOL,
    SHIPPED_SHADOW_PUDDLE, SHIPPED_PLAGUE_CLOUD, SHIPPED_GOO_AREA, SHIPPED_GOO_STATE, SHIPPED_SHADOW_DOTS,
    SHIPPED_GROUND_SLAM,
)
SHIPPED_CREATURE_DISPLAYS = (SHIPPED_BLOOD_QUAD_DISPLAY, SHIPPED_VOID_DISC_DISPLAY, SHIPPED_TOTEM_DISPLAY)

# The invisible stalker skins every kit helper wears (CDI 30844 is Valithria's, CDI 11686 the shared one).
DISPLAY_INVISIBLE_STALKER = 30844
DISPLAY_INVISIBLE_STALKER_ALT = 11686

# ===== RO Roogug (CDI 6110, QuillBoarCaster beige x1.2) =====

DISPLAY_ROOGUG = 6110
RO_VIAL = SV_PHLOGISTON_VIAL            # the Pour's thrown vial (the orange bottle)
RO_VIAL_ALT = 14859                     # fallback only: a green bottle and a puff, nothing lasts
RO_SLICK_AREA = SV_SLICK_AREA           # the unlit slick, area form (a 5 yd amber quad)
RO_SLICK_AREA_ALT = SHIPPED_GOO_AREA    # Deadmines' green goo, 4 yd
RO_SLICK_STATE = SV_SLICK_STATE         # the unlit slick on a stalker, State form
RO_SLICK_STATE_ALT = SHIPPED_GOO_STATE
RO_SPARK = 173                          # Spark's bolt to a ground point
RO_FLASH = 7140                         # Flash Fire's nova
RO_BURN = SHIPPED_FLAMEZONE_6           # the burning pool (6 yd flamezone under the 5 yd BM circle)
RO_BURN_ALT = SHIPPED_FLAMEZONE_8
RO_SWIG = 147                           # Swig: the potion in hand
RO_BELLY = 8581                         # the belly flare
RO_BELLY_ALT = 3946
RO_BELCH = SV_BELCH_20                  # Phlogiston Belch (the 20 yd flame breath)
RO_BELCH_ALT = 10940
RO_EVAP = 12200                         # the slick evaporating: a dust poof

# ===== JA Death Speaker Jargba (CDI 4644, QuillBoarWarrior armored Death's Head x1.5) =====

DISPLAY_JARGBA = 4644
JA_DOMINATE = 137                       # Dominate Mind
JA_STEP_OUT = 7964                      # Out of Body: the fade (CharProc 14)
SPELL_CLONE_ME = 45204                  # information: the Clone Me! spell id (Jargba's mirror-image body), not a visual
JA_BODY_MARK = SHIPPED_PLAGUE_RED       # the red State on the Stolen Body
JA_SPIRIT = 886                         # the spirit (ghost) look
JA_MIGHT = 219                          # Borrowed Might: Cleave swoosh
JA_MENDING = 57                         # Borrowed Mending: Greater Heal
JA_MENDING_ALT = 135
JA_FURY = 8377                          # Borrowed Fury: Whirlwind
JA_FURY_ALT = 7428
JA_AIM = 3299                           # Borrowed Aim: Arcane Shot at the player's feet
JA_AIM_ALT = 67
JA_AIM_ALT_2 = 3962
JA_REEL = 3239                          # the Reel mark
JA_REEL_ALT = SHIPPED_HEAD_CURSE
JA_WHOLE = 6682                         # Made Whole
JA_FIFTH = 8083                         # the fifth-beat slam

# ===== AG Aggem Thorncurse (CDI 6097, QuillBoar Death's Head x1.5) =====

DISPLAY_AGGEM = 6097
DISPLAY_BOAR_SPIRIT = 4716              # the Boar Spirit (Boar, CreatureModelAlpha 128: already half-transparent)
AG_THORN_STATE = 7460                   # Thorncurse on the carrier: the Thorns State wreath (slot 1)
AG_THORN_TINT = 855                     # Curse of Thorns' red tint (slot 2; two slots together [unverified])
AG_SUMMON = 878                         # the Boar Spirit's summon
AG_WINDUP = 519                         # the wind-up roar, cast on the boar itself ONLY (never a charge, no target)
AG_CHARGE = 867                         # the charge streak along the lane
AG_CHARGE_ALT = 11183
AG_DAZE = 399                           # the daze swirl (its State only)
AG_HOOF = 858                           # Hoofbeats: ground shake
AG_FREED = 4343                         # the spirit freed

# ===== RA Overlord Ramtusk (CDI 4652, QuillBoarWarrior armored white x1.6) =====

DISPLAY_RAMTUSK = 4652
DISPLAY_BANNER = 14542                  # BattleStandard_Horde at BANNER_SCALE (Blackrock Spire's Skull Banner display)
DISPLAY_TOTEMIC = 6112                  # the War Band Totemic
DISPLAY_BERSERKER = 6103                # the War Band Berserker
DISPLAY_SPEARHIDE = 6078                # the stock Spearhide
GODI_BANNER_ALT = 6707                  # ClanBanner07Warsong, a red banner with a fanged maw (0.9 x 2.4 x 6.5 yd)
GODI_BANNER_ALT_2 = 5111
GODI_BANNER_ALT_3 = 5652
GODI_BANNER_CURSED = 6388               # the planted cursed (heroic) banner, the Forsaken look
RA_PLANT = 4363                         # the planter's HANDS only (a conjure glow and a throw pose), never the banner
RA_HELD = 6823                          # the Horde CTF flag State on the Chest (the held banner)
RA_HELD_ALT = 12863
RA_HELD_CURSED = 9584                   # the Forsaken banner State (the cursed held banner, heroic)
RA_MARKS = SHIPPED_SHADOW_DOTS          # Marks of the Dead
RA_SHOUT = 246                          # the war shout
RA_CHARGE = 867
RA_OFF_BALANCE = 399                    # Off Balance: the daze swirl (State only)
RA_SPEAR = 11993                        # Spear Throw (the HumanSpear01 missile, Blackrock Spire's pick)
RA_SPEAR_ALT = 12689
RA_SPEAR_ALT_2 = 3962
RA_CLAP = 145                           # Thunderclap (the 10 yd ring)
RA_HEAL = 58
RA_FIXATE = 3239
RA_FRENZY = 870

# ===== HA Earthcaller Halmgar (CDI 6102, QuillBoarCaster brown x1.6) =====

DISPLAY_HALMGAR = 6102
DISPLAY_RUMBLER = 9589                  # the Stone Rumbler (model info 0.217 / 1.05: check under heroic growth)
DISPLAY_TOTEM = 4588                    # the Earthbind Totem
DISPLAY_TOTEM_ALT = SHIPPED_TOTEM_DISPLAY
HA_TOTEM_LAND = 12200                   # a totem set down: a dust poof
HA_TREMOR = 858                         # the slam's wind-up shake
HA_SLAM = SHIPPED_GROUND_SLAM           # Wailing Caverns' Ground Slam copy (ring 6.9 yd under the 8 yd circle)
HA_SLAM_ALT = 8083
HA_SLOW = 145                           # the Earthbind slow pulse
HA_RESUMMON = 1643                      # the Rumbler resummoned

# ===== AT Agathelos the Raging (CDI 2450, Boar ivory armored x3.0) =====

DISPLAY_AGATHELOS = 2450
AT_RAMPAGE = 879                        # the Rampage ring and shake
AT_RAGE_GLOW = 870                      # the Rage tint
AT_GORE_LUNGE = 11183                   # Gore's lunge: Blood Swoop trail and dust
AT_GORE_LUNGE_ALT = 867
AT_GORE_HIT = 39
AT_GORE_BLEED = 376                     # the bleed State (stock row, Blackrock Spire's pick)
AT_GORE_BLEED_ALT = 15286
AT_SWEEP = 219                          # Tusk Sweep's swing (Cleave base)
AT_LFD = SHIPPED_HEAD_CURSE             # Left for Dead (a head State)
AT_LFD_ALT = SHIPPED_PLAGUE_RED

# ===== BH Blind Hunter (CDI 4735, FelBat white x0.45) =====

DISPLAY_BLIND_HUNTER = 4735
BH_SHOCK = 97
BH_SCREECH = 875                        # Piercing Screech (hands, ring, shake 3, silence breath)
BH_SCREECH_ALT = 798
BH_DIVE = 11183                         # the dive: Blood Swoop
BH_DIVE_ALT = 867
BH_DIVE_ALT_2 = 1104
BH_LOST = 3239                          # Lost: Hunter's Mark head State
BH_LOST_ALT = SHIPPED_HEAD_CURSE
BH_HASTE = 870

# ===== CH Charlga Razorflank (CDI 4642, QuillBoarCaster pink x1.4) and Our New Allies =====

DISPLAY_CHARLGA = 4642
DISPLAY_POOL = SHIPPED_BLOOD_QUAD_DISPLAY  # pools and stains: the blood quad at pool_scale(r), rising 0.3 to 1.0
DISPLAY_TAINT_POOL_ALT = SHIPPED_VOID_DISC_DISPLAY
DISPLAY_RISEN = 11386                   # the Risen Death's Head (a Razorfen Downs zombie)
DISPLAY_RISEN_ALT = 11383
DISPLAY_ABOMINATION = 11384             # the Plagued Abomination at ABOMINATION_SCALE
DISPLAY_CRONE = 6120                    # ruling #27 A: the caster zombie quilboar; needs the model info UPDATE
DISPLAY_CRONE_ALT = 6124                # Plaguemaw's zombie at x1.5 (no SQL)
CH_TAINT = SHIPPED_SHADOW_POOL          # the darkening pool: the shadow State on top of the quad
CH_TAINT_ALT = SHIPPED_SHADOW_PUDDLE
CH_SPLASH = 15253                       # the Stir the Blood splash (blood rain impact)
CH_SPLASH_ALT = 9312
CH_DRUNK = 15286                        # Blood Boil State
CH_SWOLLEN = 860
CH_DRINK = 147                          # the potion in hand (no quilboar drink pose)
CH_RENEW = 280
CH_BOLT = 36
CH_PURITY_CAST = 154                    # the Purity bar: the stock Purity 8361's cast visual (D8 request, INT)
CH_PURITY_IMPACT = 11117
CH_STIR_CAST = 8508                     # the Stir the Blood bar: the stock Blood Heal 36476's look (F-1e, F-2)
CH_PLAGUE_PATCH = SHIPPED_GOO_AREA      # Festering Ground: the green goo patch, area form
CH_PLAGUE_PATCH_STATE = SHIPPED_GOO_STATE
CH_ABOM_CLOUD = SHIPPED_PLAGUE_CLOUD    # the Abomination's 8 yd cloud
CH_RISE = 344                           # a Risen rising

# ===== TB The Tainted Blood (mini boss) =====

DISPLAY_TAINTED_BLOOD = 11140           # the Tainted Blood
DISPLAY_TAINTED_BLOOD_ALT = 25176
DISPLAY_CLOT = 4266                     # a Clot
DISPLAY_CLOT_ALT = 4535
TB_CURSE = 876
TB_PUDDLE = SHIPPED_SHADOW_POOL         # the tainted puddle (black on the cave floor)
TB_PUDDLE_ALT = SHIPPED_SHADOW_PUDDLE

# Boss-code names (SpellVisual ids), their WP and the owners of every display / GO name.
BOSS_CODES = {
    "RO": "Roogug", "JA": "Jargba", "AG": "Aggem", "RA": "Ramtusk", "HA": "Halmgar", "AT": "Agathelos",
    "BH": "Blind Hunter", "CH": "Charlga", "TB": "Tainted Blood",
}
ALL_BOSSES = tuple(BOSS_CODES.values())
HARD_MODE_OWNER = "Our New Allies"
ALL_OWNERS = (*ALL_BOSSES, HARD_MODE_OWNER)
# Names under a boss prefix that are not SpellVisual ids (emotes, scales, colors); none yet.
NOT_SPELL_VISUAL_NAMES = frozenset()

# Which boss WP wires each DISPLAY_ / GODI_ / SHIPPED_ / SV_ name (a boss-code name belongs to its prefix's boss).
_OWNED = (
    ("Roogug", "DISPLAY_ROOGUG", "SV_PHLOGISTON_VIAL", "SV_SLICK_AREA", "SV_SLICK_STATE", "SV_BELCH_20",
     "SHIPPED_FLAMEZONE_6", "SHIPPED_FLAMEZONE_8", "SHIPPED_GOO_AREA", "SHIPPED_GOO_STATE"),
    ("Jargba", "DISPLAY_JARGBA", "SHIPPED_PLAGUE_RED", "SHIPPED_HEAD_CURSE"),
    ("Aggem", "DISPLAY_AGGEM", "DISPLAY_BOAR_SPIRIT"),
    ("Ramtusk", "DISPLAY_RAMTUSK", "DISPLAY_BANNER", "DISPLAY_TOTEMIC", "DISPLAY_BERSERKER", "DISPLAY_SPEARHIDE",
     "GODI_BANNER_ALT", "GODI_BANNER_ALT_2", "GODI_BANNER_ALT_3", "GODI_BANNER_CURSED", "SHIPPED_SHADOW_DOTS"),
    ("Halmgar", "DISPLAY_HALMGAR", "DISPLAY_RUMBLER", "DISPLAY_TOTEM", "DISPLAY_TOTEM_ALT", "SHIPPED_GROUND_SLAM",
     "SHIPPED_TOTEM_DISPLAY"),
    ("Agathelos", "DISPLAY_AGATHELOS", "SHIPPED_HEAD_CURSE", "SHIPPED_PLAGUE_RED"),
    ("Blind Hunter", "DISPLAY_BLIND_HUNTER", "SHIPPED_HEAD_CURSE"),
    ("Charlga", "DISPLAY_CHARLGA", "DISPLAY_POOL", "DISPLAY_TAINT_POOL_ALT", "SHIPPED_BLOOD_QUAD_DISPLAY",
     "SHIPPED_VOID_DISC_DISPLAY", "SHIPPED_SHADOW_POOL", "SHIPPED_SHADOW_PUDDLE", "SHIPPED_GOO_AREA",
     "SHIPPED_GOO_STATE"),
    ("Tainted Blood", "DISPLAY_TAINTED_BLOOD", "DISPLAY_TAINTED_BLOOD_ALT", "DISPLAY_CLOT", "DISPLAY_CLOT_ALT",
     "SHIPPED_SHADOW_POOL", "SHIPPED_SHADOW_PUDDLE"),
    (HARD_MODE_OWNER, "DISPLAY_RISEN", "DISPLAY_RISEN_ALT", "DISPLAY_ABOMINATION", "DISPLAY_CRONE",
     "DISPLAY_CRONE_ALT", "SHIPPED_PLAGUE_CLOUD", "SHIPPED_GOO_AREA", "SHIPPED_GOO_STATE"),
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
    """The WPs that wire a constant (a boss-code name has its prefix's boss; the rest are in OWNERS). The hard mode
    (Our New Allies) also wires Charlga's looks; its own names are listed in OWNERS."""
    if name in OWNERS:
        return OWNERS[name]
    for code, boss in BOSS_CODES.items():
        if name.startswith(f"{code}_"):
            return (boss, HARD_MODE_OWNER) if code == "CH" else (boss,)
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
# The GO alternates are stock displays too (they are checked for existence like the primaries).
STOCK_GAMEOBJECT_DISPLAYS = tuple(sorted(
    {value for name, value in globals().items() if name.startswith("GODI_") and type(value) is int}
    - set(MINTED_GAMEOBJECT_DISPLAYS)))
