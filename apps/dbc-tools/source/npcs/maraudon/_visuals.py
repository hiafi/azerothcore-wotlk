"""
Maraudon build, WP V: the visual ids the encounter files use, one place (not loaded on its own: the leading underscore
keeps the package loader from treating it as a declaration file; boss files import it with
`from ._visuals import ...`, like `_common.py` and razorfen_downs/_visuals.py). A boss WP asks for a change in its
report; nobody else edits this file.

Source: .agents/plans/maraudon-build/maraudon-build.VISUALS-REPORT.md (Part 1 per boss, Part 2 the 21 new rows, the
"Per-boss id constants" list) and HANDOFF s3.3 and s3.10 with the user rulings of s10. Ids, kits, mesh bounds and
textures were read, nothing was rendered, so every look is unconfirmed until seen in game (the "V smoke" list in the
GM tasks). The user confirmed the ground circles show on water at Noxxion's pond, Rotgrip's shallows and Celebras's
lake: no water fallback is wired.

Kinds of constant (as razorfen_downs/_visuals.py):

- MINTED (client patch-M, by apps/dbc-tools/patch_maraudon_vfx_models.py): `SV_*` (94170-94190) and `CDI_*`
  (90420-90423). They must equal the patch script's constants (lib/test_mara_visuals.py pins it), all inside the
  reserved blocks of ids.yaml `maraudon`. No game object display or sound is minted: Zaetar's Remains is the stock GODI
  3171 and the hedges are creatures on the stock CDI 28634.
- SHIPPED (already in patch-M or the working copy: earlier builds): `SHIPPED_*`.
- STOCK: ids that already exist in the 3.3.5 client. Nothing ships.
- TELEGRAPH MARKERS (kit displays 91000-93999) are not named here: the boss files use the mod-boss-mechanics registry
  kinds and `Color(...)`.
- BOSS-CODE names (the spec's mechanic id prefixes): NX Noxxion, RL Razorlash, VY Lord Vyletongue, ME Meshlok the
  Harvester, CE Celebras the Cursed, RG Rotgrip, LS Landslide, GZ Tinkerer Gizlock, TH Princess Theradras, HM Mother of
  the Centaur (the hard mode), QU quest NPCs.

Prefixes tell the table of an id: `SV_` / `SHIPPED_` / `<boss code>_` are SpellVisual ids unless the name ends in
`_CDI` (creature display, any prefix) or `_GODI` (game object display). Floats are scales and never ids. `*_FALLBACK`
are VR alternates (one-constant swaps if the playtest rejects the pick).

Boss files today carry local names for the same picks (noxxion.py NX_*, razorlash.py RL_*, lord_vyletongue.py VY_*,
meshlok.py SV_* and CDI_*, celebras_the_cursed.py SV_* and CDI_*); lib/test_mara_visuals.py pins each local value
against the name here, so a swap to `from ._visuals import NX_SHED_LAND` is a one-line change per name.

Looks that must NOT be wired as an id (VISUALS-REPORT flags; the test pins them): Slime Puddle 14860, Smoke Cloud 1164,
War Stomp 2355, Bomb 148, Flash Bomb 12861 (as the stock row), Dragon Gun 2857 (as the stock row), Trample 672,
Cosmetic Chains 11917, Storm of Grief 11142, Stoneskin 366, Tranquility 1283, Dust Field 6259, Theradras Boulder 1506,
Razorlash Lash 9256, Cave In 8455 and Repulsive Gaze 247 (the last two are Sunken Temple donors), the Kneel 68442, the
dead Thornwood GODI 7938-7940, Fiery Boulder display 15435 and the Shardling "display 12293" (Landslide's own giant).

SCALES (read before wiring a display): `Unit::SetDisplayId(id, scale)` sets the OBJECT scale and the client multiplies
it by the display row's own CreatureModelScale (the mound is 0.5 and the War Standard 0.25 in their rows).
`creature_model_info` radius and reach are the values AT OBJECT SCALE 1 and include the display row's scale; the core
multiplies them by the object scale.
"""

# --- Colors -----------------------------------------------------------------------------------------------------------

# BM marker colors (mod-boss-mechanics README "Colors").
MARKER_DEFAULT = "red"                  # what hurts
MARKER_GET_IN = "blue"                  # get-in: Soak, Stack
MARKER_LINGERING = "yellow"             # a lingering harmless zone
BM_COLORS = ("red", "yellow", "blue", "purple", "orange", "green", "teal", "white", "black")

# --- Minted (patch-M) -------------------------------------------------------------------------------------------------

# SpellVisual ids. The patch script has the rows (SpellVisual = Kit = EffectName number where they have them).
SV_SMOKE_CLOUD = 94170          # Smoke Cloud State: BlackRadiationFog at 4.5 (SV 1164 is one-shot)
SV_SHED_LAND = 94171            # Shed landing burst: BloodyExplosionGreen x2 (SV 14765 has no ImpactKit)
SV_REAP = 94172                 # Reap cone: Cleave_Cast_Base at 4.0 on anim 16
SV_TWISTED_BEAM = 94173         # Twisted beam: a ChannelKit copy of chain 173 on anim 32
SV_WRATH = 94174                # Wrath: SV 3860 on anim 32
SV_ROOTS = 94175                # Entangling Roots: SV 38 on anim 32
SV_FORCES = 94176               # Corrupt Forces of Nature: SV 32 on anim 32
SV_AVALANCHE = 94177            # Avalanche cast: SV 6199 without its StunSwirl, shake 26 kept
SV_LANE_DUST = 94178            # Lane dust: grounddust at 1.5 as a State (not the donor SV 8455)
SV_BOULDER_BODY = 94179         # Boulder body: Boulder_Missile at 8.0 as a State on a stalker (about 4.2 yd)
SV_BOMB = 94180                 # Bomb: a copy of the mine blast SV 889
SV_FLASH = 94181                # Flash: SV 12861 without its Fear State
SV_DRAGON_GUN = 94182           # Dragon Gun: SV 2857 with the breath at 1.6 (about 20 yd)
SV_MINE_GLOW = 94183            # Mine glow: flare_state_base at 0.3 as a State
SV_MINE_FURROW = 94184          # Mine furrow: BurrowEarth_Brown at 0.35 as a State
SV_BOULDER_MARK = 94185         # Boulder mark: a boulder model on the head attachment with a Z offset
SV_BOULDER_LAND = 94186         # Boulder land: SV 10475 on anim 32
SV_DUST_FIELD = 94187           # Dust Field State: SandVortex_State_Base at 1.5
SV_DUST_DEVIL = 94188           # Dust Devil State: CycloneEarth_State at 1.0
SV_STONE_CRUST = 94189          # Stone Crust State: GrizzlyHills_Boulder01 at 0.8
SV_GAZE = 94190                 # Gaze copy: SV 247 ring x10 on anim 32, no Fear State (not the donor SV 247)
MINTED_SPELL_VISUALS = (
    SV_SMOKE_CLOUD, SV_SHED_LAND, SV_REAP, SV_TWISTED_BEAM, SV_WRATH, SV_ROOTS, SV_FORCES, SV_AVALANCHE, SV_LANE_DUST,
    SV_BOULDER_BODY, SV_BOMB, SV_FLASH, SV_DRAGON_GUN, SV_MINE_GLOW, SV_MINE_FURROW, SV_BOULDER_MARK, SV_BOULDER_LAND,
    SV_DUST_FIELD, SV_DUST_DEVIL, SV_STONE_CRUST, SV_GAZE,
)

# Creature displays (CDI and CMD share the number; each has a server `creature_model_info` row, same SQL).
CDI_PILLAR = 90420              # Bond pillar: ID_Pillar (GODI 7787, 3.4 x 3.8 x 8.75 yd)
CDI_STUMP = 90421               # the broken pillar: ID_PillarBase (display swap)
CDI_MINE_MOUND = 90422          # a buried mine: DirtMound01 at 0.5 (display scale)
CDI_WAR_STANDARD = 90423        # the War Standard: BannerCentaur01 at 0.25 (display scale, about 4.9 yd tall)
MINTED_CREATURE_DISPLAYS = (CDI_PILLAR, CDI_STUMP, CDI_MINE_MOUND, CDI_WAR_STANDARD)
MINTED_GAMEOBJECT_DISPLAYS = ()  # Zaetar's Remains is stock GODI 3171; hedges are creatures on CDI 28634

# Their fallbacks (what a boss uses if the playtest rejects the minted look); absent means none (the BM shape is the
# truth: the stock rows are WRONG, see the module docstring).
SV_SMOKE_CLOUD_FALLBACK = 94120         # BFD's Murk (BlackRadiationFog x3, about 8 yd)
SV_SHED_LAND_FALLBACK = 12200           # stock DustCloud x2
SV_LANE_DUST_FALLBACK = 12200           # stock DustCloud x2
SV_MINE_GLOW_FALLBACK = 90952           # shipped Stockade lantern light (10 yd: too large, BM Mine ring is the read)
SV_DUST_DEVIL_FALLBACK = 90813          # shipped Uldaman dust devil x0.45 (too small)
SV_BOULDER_LAND_FALLBACK = 10996        # stock Boulder with the 4x missile

# --- Shipped (patch-M and the working copy) ---------------------------------------------------------------------------

SHIPPED_GOO_AREA = 90342                # Gnomeregan goo, persistent area (never SV 14860, a 47.8 yd mesh)
SHIPPED_GOO_STATE = 90343               # the State form: Noxxion's puddle (about 8 yd across at x0.167)
SHIPPED_VINE_CHANNEL = 94006            # Dire Maul vine channel (CHAIN 818 Beam_VineGreen): Razorlash's Lash
SHIPPED_GLINT = 90854                   # shipped chest tint: Vyletongue's Glint
SHIPPED_RIPE_TINT = 90812               # Uldaman Jade Spines green tint: Meshlok's ripe pod
SHIPPED_STOMP = 90752                   # shipped ThunderClap: Meshlok's War Stomp (SV 2355 carries a StunSwirl)
SHIPPED_CALM = 94012                    # shipped State (about 6 yd): Lucid Celebras's calm (no kneel animation)
SHIPPED_GEYSER = 94117                  # shipped geyser: the treants rising
SHIPPED_GROUNDED = 90956                # shipped gray tint State: Theradras's Stoneskin
SHIPPED_CHAINS = 90704                  # shipped WhiteBeam: the Cosmetic Chains on Zaetar's spirit
SHIPPED_GRIEF = 90554                   # shipped red State: Storm of Grief
SHIPPED_BEACONS = (94014, 94015, 94016, 94017, 94018, 94019, 94020, 94021)   # Dire Maul Raid_UI_FX columns
SHIPPED_SPELL_VISUALS = (
    SHIPPED_GOO_AREA, SHIPPED_GOO_STATE, SHIPPED_VINE_CHANNEL, SHIPPED_GLINT, SHIPPED_RIPE_TINT, SHIPPED_STOMP,
    SHIPPED_CALM, SHIPPED_GEYSER, SHIPPED_GROUNDED, SHIPPED_CHAINS, SHIPPED_GRIEF, *SHIPPED_BEACONS,
    SV_SMOKE_CLOUD_FALLBACK, SV_MINE_GLOW_FALLBACK, SV_DUST_DEVIL_FALLBACK,
)
SHIPPED_CREATURE_DISPLAYS = (90980,)    # Dire Maul's blood pool: Rotgrip's Blood Slick
SHIPPED_GAMEOBJECT_DISPLAYS = ()

# The invisible stalker skin every kit helper wears.
DISPLAY_INVISIBLE_STALKER = 11686

# ===== NX Noxxion (Noxxion's Spawns, Toxic Volley, Slime Puddle, Shed; CDI 11172 WaterElemental x2) =====

NX_SHED = 14765                         # Poison Glob lob (SlimeLesserExplode 0.5 on a high parabola), no impact
NX_SHED_LAND = SV_SHED_LAND             # the landing burst (alternate: 12200)
NX_PUDDLE_AREA = SHIPPED_GOO_AREA
NX_PUDDLE_STATE = SHIPPED_GOO_STATE     # the form wired on the stalker
NX_VOLLEY = 4202                        # Toxic Volley 21687's own
NX_BODY_CDI = 11172                     # WaterElemental x2
NX_SPAWN_CDI = 5492                     # WaterElemental x0.7 (a creature_model_info row exists)

# ===== RL Razorlash (CDI 12389 Lasher x2.5: anims 32/16/127/201/202/224, no 51-54) =====

RL_LASH = SHIPPED_VINE_CHANNEL          # the vine beam from a stalker; the BM Line shows the real hitbox (3 yd)
RL_HEDGE_CDI = 28634                    # Roots_Brown, the Dire Maul Thorn Bindings wall (roots, not thorns)
RL_HEDGEROOT_CDI = 12348                # Constrictor Vine (alternate 12347)
RL_ROOTS = 13603                        # Iron Roots (about 1.2 yd; alternate SV 38 at 6 yd)
RL_VOLLEY = 6159                        # Thorn Volley 21748
RL_REAP = SV_REAP                       # the Reap cone (the BM Cone ladder gives the hitbox)
RL_BODY_CDI = 12389

# ===== VY Lord Vyletongue (CDI 12334 Satyr x2: anims 51-55, 124/125, 17) =====

VY_BOMB = 804                           # Smoke Bomb 7964's one-shot poof
VY_CLOUD = SV_SMOKE_CLOUD               # the 30 s cloud (State; SV 1164 is one-shot)
VY_CLOUD_ALT = SV_SMOKE_CLOUD_FALLBACK
VY_GLINT = SHIPPED_GLINT
VY_VANISH = 255                         # Vanish 1856
VY_VOLLEY = 10384                       # Volley 1510 (alternate 567)
VY_SHOT = 567                           # Multi-Shot's missile (Shoot 16100 has no visual)
VY_BODY_CDI = 12334                     # his own display (also the images: Clone Me! copies only the display id)
VY_STALKER_CDI = 2021                   # Putridus Shadowstalker (Satyr x1.3 blue)

# ===== ME Meshlok the Harvester (CDI 9014 BogBeast: anims 53/54) =====

ME_SEEDS = 180                          # Plant Seeds 5206 (anim only; the pod appearing is the rest)
ME_POD_CDI = 19292                      # Green Seedling, LasherOrchid x0.4 (creature_model_info 0.14 / 0.4)
ME_RIPE = SHIPPED_RIPE_TINT             # with the scale growth (no stock ripe State)
ME_SPORE = 6099                         # Spore Cloud 21547
ME_STOMP = SHIPPED_STOMP
ME_BODY_CDI = 9014

# ===== CE Celebras the Cursed (CDI 12350 Keeper x1.3: anims 32 and 16 only; Redeemed CDI 13715 alpha 128) =====

CE_BEAM = SV_TWISTED_BEAM               # the twisted channel (alternate 116)
CE_WRATH = SV_WRATH
CE_ROOTS = SV_ROOTS
CE_FORCES = SV_FORCES                   # Corrupt Forces of Nature's summon look, anim 32
CE_CALM = SHIPPED_CALM                  # the Lucid calm over the standing model (the model has no kneel)
CE_SPIRIT = 5101                        # GreenGhost_state
CE_SHADOW = 3619                        # Shadowform (the Shade shares display 12350: the tint separates it)
CE_TRANQUILITY = 11144                  # about 9 yd (never SV 1283, an 18 yd healing area on a twisted channel)
CE_RISE = SHIPPED_GEYSER
CE_TREANT_CDI = 9593                    # Ent (no Emerge anim; the geyser carries the rise)
CE_SPIRIT_CDI = 13715                   # Celebras the Redeemed (already alpha 128; no SV 8739, it would double)
CE_BODY_CDI = 12350

# ===== RG Rotgrip (CDI 13589 albino crocodile x3: anims 51, 52, 32, 16) =====

RG_BODY_CDI = 13589
RG_WHELP_CDI = 2996                     # Young Rotjaw x0.55 (model_info 0.76 / 1.375; 1609 and 4090 are 0/0)
RG_BLEED = 12808                        # Jaws of Death (a chest State)
RG_PUNCTURE = 372                       # a flash
RG_FATAL_BITE = 250
RG_THRASH = 1508                        # Sprint_Cast_Base (about a 7 yd ring)
RG_FRENZY = 870                         # red tint State plus a head glow
RG_POOL_CDI = 90980                     # Blood Slick (Dire Maul's blood pool; 10 yd quad, scale about radius / 3.3)

# ===== LS Landslide (CDI 12293 MountainGiant x1.6: anims 107/108/16, no 32 or 51-54) =====

LS_BODY_CDI = 12293                     # his own display (NOT the Shardling)
LS_SHARD_CDI = 12310                    # ElementalEarth x0.5, the Shardling (model_info 0.155 / 0.75)
LS_STALKER_CDI = DISPLAY_INVISIBLE_STALKER
LS_BOULDER = SV_BOULDER_BODY            # the Fiery Boulder body: a State on a stalker (display 15435 is InvisibleMan)
LS_ROCK = 10475                         # the thrown boulder (x2.25 missile on an arc; alternate 10512)
LS_AVALANCHE = SV_AVALANCHE
LS_LANE = SV_LANE_DUST                  # Cave In's lane (alternate 12200)
LS_BREAK = 12200                        # DustCloud x2: the boulder breaking
LS_TRAMPLE = 867                        # ChargeTrail (SV 672 is only a shout ring)
LS_KNOCK = 2069                         # Knock Away
LS_ROLL_BACK = 12187                    # Cosmetic - Boulder State 55766 (the Shardling's ride; D7)
LS_STRIKE = 39                          # Strike 13584 (D7)

# ===== GZ Tinkerer Gizlock (CDI 7125 GoblinMale) =====

GZ_BODY_CDI = 7125
GZ_MINE_CDI = 6271                      # LandMine01 (0.88 yd; anims 0/147/157), object scale 2-3
GZ_BOMB = SV_BOMB                       # the blast (never SV 148: a StunSwirl State)
GZ_FLASH = SV_FLASH                     # never SV 12861 itself (a Fear State)
GZ_GUN = SV_DRAGON_GUN                  # never SV 2857 (12.5 yd; the cone needs about 20)
GZ_GLOW = SV_MINE_GLOW                  # alternate: the BM Mine ring
GZ_FURROW = SV_MINE_FURROW
GZ_MOUND_CDI = CDI_MINE_MOUND           # the buried mound
GZ_BEACONS = SHIPPED_BEACONS            # Dire Maul Raid_UI_FX columns
GZ_SHOT = 567                           # the images' Shoot (SV 16100 is empty)
GZ_MINE_BLAST = 889                     # a mine going off (stock; VR: 10865 RISKY, 10873 WRONG; D8)

# ===== TH Princess Theradras (CDI 12292 Tharazun x2: anims 32/16/17 only, so every cast copy uses 32) =====

TH_BODY_CDI = 12292
TH_BOULDER = SV_BOULDER_LAND            # the thrown boulder landing (never SV 1506, 0.5 yd)
TH_MARK = SV_BOULDER_MARK               # the boulder over a head
TH_FIELD = SV_DUST_FIELD                # Dust Field (never SV 6259, a one-shot)
TH_GAZE = SV_GAZE                       # Repulsive Gaze (never SV 247, a Sunken Temple donor)
TH_DEVIL = SV_DUST_DEVIL                # Dust Devil
TH_CRUST = SV_STONE_CRUST               # Stone Crust
TH_STONESKIN = SHIPPED_GROUNDED         # never SV 366 (a holy glow)
TH_CHAINS = SHIPPED_CHAINS              # never SV 11917 (0.13 yd)
TH_GRIEF = SHIPPED_GRIEF                # never SV 11142 (a ground portal); alternate SV 3619
TH_PILLAR_CDI = CDI_PILLAR
TH_STUMP_CDI = CDI_STUMP
TH_BANNER_CDI = CDI_WAR_STANDARD
TH_REMAINS_GODI = 3171                  # Zaetar's Remains: TombStoneMonument02 (3.1 yd; alternate 6750)
TH_BREAK_BONDS = 9731
TH_HEAL = 58
TH_VOLLEY = 567
TH_STAMPEDE = 867

# ===== HM Mother of the Centaur (heroic only hard mode) =====

HM_KHAN_CDI = (9427, 4860, 9433, 9441, 9418)   # the five Khans (CentaurKhan x1.5, skins gray/brown/yellow/black/white)
HM_GHOST_CDI = (12372, 12371, 12374)    # the ghosts (alpha 128)
HM_SPIRIT_CDI = 12369                   # Zaetar's Bound Spirit (Keeper x3, alpha 128; it cannot kneel either)

# ===== QU Quest NPCs =====

QU_DRYAD_CDI = 14425                    # Dryad x1.15 (Cavindra's look)

# Boss-code names (SpellVisual ids unless the name ends in _CDI or _GODI).
BOSS_CODES = {
    "NX": "Noxxion", "RL": "Razorlash", "VY": "Vyletongue", "ME": "Meshlok", "CE": "Celebras", "RG": "Rotgrip",
    "LS": "Landslide", "GZ": "Gizlock", "TH": "Theradras", "HM": "Mother of the Centaur", "QU": "Quests",
}
# Names under a boss prefix that are not SpellVisual ids (a color, a note, a scale).
NOT_SPELL_VISUAL_NAMES = frozenset()

_ALL_BEACONS = frozenset(GZ_BEACONS)


def _boss_ints() -> dict[str, int]:
    prefixes = tuple(f"{code}_" for code in BOSS_CODES)
    return {name: value for name, value in globals().items()
            if name.startswith(prefixes) and type(value) is int and name not in NOT_SPELL_VISUAL_NAMES}


def _spell_visuals() -> set[int]:
    """Every SpellVisual id named above by a boss-code constant (an int constant whose name is not a display)."""
    return ({value for name, value in _boss_ints().items() if not name.endswith(("_CDI", "_GODI"))} | _ALL_BEACONS)


# Every stock SpellVisual id above (the SpellVisual existence check): the boss-code constants and the `SV_*_FALLBACK`
# ints minus minted and shipped.
STOCK_SPELL_VISUALS = tuple(sorted(
    (_spell_visuals() | {value for name, value in globals().items()
                         if name.startswith("SV_") and name.endswith("_FALLBACK") and type(value) is int})
    - set(MINTED_SPELL_VISUALS) - set(SHIPPED_SPELL_VISUALS)
))

_CREATURE_DISPLAYS = (
    {value for name, value in _boss_ints().items() if name.endswith("_CDI")}
    | {value for name, value in globals().items() if name.startswith("DISPLAY_") and type(value) is int}
    | set(HM_KHAN_CDI) | set(HM_GHOST_CDI) | {HM_SPIRIT_CDI}
)
STOCK_CREATURE_DISPLAYS = tuple(sorted(
    _CREATURE_DISPLAYS - set(MINTED_CREATURE_DISPLAYS) - set(SHIPPED_CREATURE_DISPLAYS)))
STOCK_GAMEOBJECT_DISPLAYS = tuple(sorted(
    {value for name, value in _boss_ints().items() if name.endswith("_GODI")} - set(MINTED_GAMEOBJECT_DISPLAYS)))
