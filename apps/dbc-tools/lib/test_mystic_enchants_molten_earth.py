"""
Classless enchants W6, Molten Earth: the spells `source/world/mystic_enchants_molten_earth.py` declares, the definition
`lib/mystic_enchants_w6/molten_earth.py`, the masks (the patch takes Fire Nova's talents and nothing reads it as Super
Heated; Super Heated names the direct Fire spells of two families), the proc row and the bindings. The rules every
enchant keeps are `lib/test_mystic_enchants.py`.
"""

from __future__ import annotations

import re
import struct
import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
REPO_ROOT = TOOL_ROOT.parent.parent
sys.path.insert(0, str(TOOL_ROOT))

from lib import dbcfmt, lint, source, spell_tables, state  # noqa: E402
from lib import mystic_enchants_kit as kit  # noqa: E402
from lib import mystic_enchants_types as T  # noqa: E402
from lib import test_id_blocks as id_blocks  # noqa: E402
from lib.dsl import registry  # noqa: E402
from lib.mystic_enchants_w5 import fire_watch as FW  # noqa: E402
from lib.mystic_enchants_w6 import molten_earth as P  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_molten_earth.py"
CLASSES = TOOL_ROOT / "source" / "classes"
HEADER = REPO_ROOT / "src" / "server" / "game" / "Entities" / "Player" / "EnchantMoltenEarth.h"
SCRIPT = REPO_ROOT / "src" / "server" / "scripts" / "Custom" / "custom_enchant_molten_earth.cpp"
SPELL_ICON_DBC = Path("/home/plex/wow_server/azerothcore-wotlk/apps/dbc-tools/var/model-visual-dbc/DBFilesClient/"
                      "SpellIcon.dbc")
FIRST, LAST = 227510, 227529

FIRE = 4
FAMILY_MAGE, FAMILY_SHAMAN = 3, 11
SCHOOL_DAMAGE, PERSISTENT_AREA_AURA = 2, 27
AURA_DUMMY, AURA_PERIODIC_DAMAGE, AURA_ADD_PCT_MODIFIER = 4, 3, 108
TARGET_UNIT_DEST_AREA_ENEMY, TARGET_DEST_DYNOBJ_ENEMY, TARGET_DEST_TARGET_ENEMY = 16, 28, 53
SPELLMOD_DAMAGE = 0
ATTR3_SUPPRESS_CASTER_PROCS = 0x10000
ATTR0_DO_NOT_DISPLAY = 0x80
DEFENSE_MAGIC = 1
FIRE_NOVA_DAMAGE = 8349
FIRE_NOVA_D1 = 0x80040000
ICE_LANCE_ICON = 186
LIVE = spell_tables.dsl_live_data(
    state.load_stock_rows(dbcfmt.TALENT), spell_tables.load_live_item_template_rows,
    lambda: state.load_existing_rows(dbcfmt.SKILLLINEABILITY), lambda: state.load_stock_rows(dbcfmt.CHRCLASSES),
    lambda: state.load_stock_rows(dbcfmt.SKILLLINEABILITY))


def masks(entry: dict, prefix: str = "SpellClassMask_") -> tuple[int, int, int]:
    return tuple(int(entry["raw_overrides"].get(f"{prefix}{word}", 0)) for word in (1, 2, 3))


def matches(effect_mask: tuple[int, ...], spell_mask: tuple[int, ...]) -> bool:
    return any(a & b for a, b in zip(effect_mask, spell_mask))


def load_package(name: str) -> dict[int, dict]:
    return {s["id"]: s for s in registry.load_class_package(
        CLASSES / name, ids_cfg=IDS, trainer_index=id_blocks._AnyTrainer(), existing_group_ids=id_blocks._AnySet(),
        existing_creature_rows=id_blocks._AnyRows(), shapeshift_index=state.load_stock_rows(dbcfmt.SPELLSHAPESHIFTFORM),
        live_data=LIVE, creature_columns=spell_tables.CREATURE_TEMPLATE_COLUMNS,
        creature_defaults=spell_tables.CREATURE_TEMPLATE_DEFAULTS).spells}


class MoltenEarthTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = registry.load_class_file(SOURCE, ids_cfg=IDS)
        cls.spells = {s["id"]: s for s in cls.reg.spells}
        cls.scripts = {(row["spell_id"], row["ScriptName"]) for row in cls.reg.spell_script_names}
        cls.shaman = load_package("shaman")
        cls.mage = load_package("mage")
        cls.patch = cls.spells[P.SPELL_MOLTEN_EARTH_PATCH]

    def raw(self, spell: dict, column: str):
        return spell["raw_overrides"].get(column, 0)

    def test_the_ids(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual((enchant.id, enchant.aura, enchant.item), (73, FIRST, 79271))
        self.assertEqual((P.SPELL_MOLTEN_EARTH_PATCH, P.SPELL_SUPER_HOT, P.SPELL_SUPER_HEATED,
                          P.SPELL_SUPER_HEATED_SHAMAN), (FIRST + 1, FIRST + 2, FIRST + 3, FIRST + 4))
        header = HEADER.read_text()
        for name, value in (("SPELL_MOLTEN_EARTH_AURA", P.SPELL_MOLTEN_EARTH_AURA),
                            ("SPELL_MOLTEN_EARTH_PATCH", P.SPELL_MOLTEN_EARTH_PATCH),
                            ("SPELL_SUPER_HOT", P.SPELL_SUPER_HOT), ("SPELL_SUPER_HEATED", P.SPELL_SUPER_HEATED),
                            ("SPELL_SUPER_HEATED_SHAMAN", P.SPELL_SUPER_HEATED_SHAMAN)):
            self.assertRegex(header, rf"{name}\s*= {value},")
        self.assertRegex(header, r"CLAUSE_PATCH\s*= 1,[\s\S]*CLAUSE_SUPER_HOT\s*= 2,")

    def test_every_spell_is_in_the_block(self):
        self.assertEqual(sorted(self.spells), list(range(FIRST, FIRST + 5)))
        for spell_id in self.spells:
            self.assertTrue(FIRST <= spell_id <= LAST, spell_id)

    def test_the_patch_is_a_hit_now_and_a_burn_over_four_seconds(self):
        hit, burn = self.patch["effect1"], self.patch["effect2"]
        self.assertEqual((hit["type"], hit["implicit_target_a"], hit["implicit_target_b"]),
                         (SCHOOL_DAMAGE, TARGET_DEST_TARGET_ENEMY, TARGET_UNIT_DEST_AREA_ENEMY))
        self.assertEqual((burn["type"], burn["apply_aura"], burn["implicit_target_a"]),
                         (PERSISTENT_AREA_AURA, AURA_PERIODIC_DAMAGE, TARGET_DEST_DYNOBJ_ENEMY))
        self.assertEqual(hit["radius_yards"], burn["radius_yards"])
        self.assertEqual(self.patch["duration_ms"], 4000)
        self.assertEqual(burn["amplitude"], 1000)
        self.assertEqual((P.PATCH_AP_POTENCY, P.PATCH_DOT_AP_POTENCY), (30.0, 30.0))

    def test_the_patch_reads_attack_power_and_a_quarter_on_spell_power(self):
        self.assertEqual(P.PATCH_SP_SHARE, kit.STRIKE_HIT_SP_SHARE)
        hit, burn = self.patch["effect1"]["_potency"], self.patch["effect2"]["_potency"]
        self.assertAlmostEqual(hit["total_potency"], P.PATCH_AP_POTENCY * (1 + P.PATCH_SP_SHARE))
        self.assertAlmostEqual(burn["total_potency"], P.PATCH_DOT_AP_POTENCY / P.PATCH_TICKS * (1 + P.PATCH_SP_SHARE))
        # The same AP to SP split on both effects (a quarter of the AP potency on spell power).
        self.assertAlmostEqual(hit["sp_coefficient"] / hit["ap_coefficient"],
                               burn["sp_coefficient"] / burn["ap_coefficient"])
        self.assertEqual(self.raw(self.patch, "DefenseType"), DEFENSE_MAGIC)
        self.assertTrue(self.raw(self.patch, "AttributesEx3") & ATTR3_SUPPRESS_CASTER_PROCS)
        self.assertEqual(self.raw(self.patch, "SpellLevel"), P.SPELL_LEVEL)

    def test_the_patch_takes_fire_novas_talents_and_not_super_heated(self):
        patch = masks(self.patch)
        self.assertEqual(self.raw(self.patch, "SpellClassSet"), FAMILY_SHAMAN)
        self.assertEqual(patch, (0, 0x40000, 0))
        self.assertTrue(patch[1] & masks(self.shaman[FIRE_NOVA_DAMAGE])[1])
        # Every Fire Nova reader in the shaman data names the patch's bit too.
        readers = [(i, letter) for i, s in self.shaman.items() for letter in "ABC"
                   if self.raw(s, "SpellClassSet") == FAMILY_SHAMAN
                   and masks(s, f"EffectSpellClassMask{letter}_")[1] & FIRE_NOVA_D1
                   and masks(s, f"EffectSpellClassMask{letter}_")[1] != 0xFFFFFFFF]
        self.assertTrue(readers)
        for spell_id, letter in readers:
            self.assertTrue(matches(masks(self.shaman[spell_id], f"EffectSpellClassMask{letter}_"), patch),
                            (spell_id, letter))
        shaman_half = masks(self.spells[P.SPELL_SUPER_HEATED_SHAMAN], "EffectSpellClassMaskA_")
        self.assertFalse(matches(shaman_half, patch))
        self.assertTrue(matches(shaman_half, masks(self.shaman[FIRE_NOVA_DAMAGE])))

    def test_super_heated_names_the_direct_fire_spells_of_both_families(self):
        mage_half = self.spells[P.SPELL_SUPER_HEATED]
        shaman_half = self.spells[P.SPELL_SUPER_HEATED_SHAMAN]
        for spell, family, hidden in ((mage_half, FAMILY_MAGE, False), (shaman_half, FAMILY_SHAMAN, True)):
            effect = spell["effect1"]
            self.assertEqual((effect["apply_aura"], effect["misc_value"], effect["base_points"] + 1),
                             (AURA_ADD_PCT_MODIFIER, SPELLMOD_DAMAGE, P.SUPER_HEATED_PCT))
            self.assertEqual(self.raw(spell, "SpellClassSet"), family)
            self.assertEqual(self.raw(spell, "ProcCharges"), 1)
            self.assertEqual(bool(spell["attributes"] & ATTR0_DO_NOT_DISPLAY), hidden)
            self.assertEqual(spell["duration_ms"], P.BUFF_DURATION_S * 1000)
        mage = masks(mage_half, "EffectSpellClassMaskA_")
        for spell_id in (133, 2136, 2120, 2948, 11366, 31661, 11113, 44614, 44461):
            self.assertTrue(matches(mage, masks(self.mage[spell_id])), spell_id)
        for spell_id in (116, 30455, 5143, 120, 44457):  # Frostbolt, Ice Lance, Arcane Missiles, Cone of Cold, LB DoT
            if spell_id in self.mage:
                self.assertFalse(matches(mage, masks(self.mage[spell_id])), spell_id)
        shaman = masks(shaman_half, "EffectSpellClassMaskA_")
        for spell_id in (8050, 51505, FIRE_NOVA_DAMAGE):
            self.assertTrue(matches(shaman, masks(self.shaman[spell_id])), spell_id)
        for spell_id in (P.LAVA_LASH, 403, 421, 8042, 8056, 202202):   # Flametongue Attack too
            self.assertFalse(matches(shaman, masks(self.shaman[spell_id])), spell_id)
        self.assertEqual(list(self.reg.spell_procs)[0]["SpellId"], P.SPELL_MOLTEN_EARTH_AURA)

    def test_the_proc_row(self):
        (row,) = self.reg.spell_procs
        self.assertEqual((row["SpellId"], row["SchoolMask"], row["SpellFamilyName"]), (FIRST, FIRE, 0))
        self.assertEqual((row["ProcFlags"], row["SpellTypeMask"], row["SpellPhaseMask"], row["HitMask"]),
                         (0x10000, 0x1, 0x2, 0x2))
        self.assertTrue(row["AttributesMask"] & 0x2)    # triggered casts (Fire Nova's eruption)

    def test_the_buffs_are_never_saved(self):
        attrs = {row["spell_id"]: row for row in self.reg.custom_attrs}
        for spell_id in (P.SPELL_SUPER_HOT, P.SPELL_SUPER_HEATED, P.SPELL_SUPER_HEATED_SHAMAN):
            self.assertIn(spell_id, attrs)
        self.assertEqual(self.spells[P.SPELL_SUPER_HOT]["effect1"]["base_points"] + 1, P.SUPER_HOT_PCT)
        self.assertEqual((P.SUPER_HOT_PCT, P.SUPER_HEATED_PCT), (30, 30))

    def test_the_bindings(self):
        expected = {(P.SPELL_MOLTEN_EARTH_AURA, "spell_custom_molten_earth_enchant"),
                    (P.SPELL_SUPER_HEATED, "spell_custom_molten_earth_super_heated"),
                    (P.SPELL_SUPER_HEATED_SHAMAN, "spell_custom_molten_earth_super_heated")}
        expected |= {(lash, "spell_custom_molten_earth_lash") for lash in FW.LAVA_LASH_SPELLS}
        self.assertEqual(self.scripts, expected)
        self.assertEqual(set(FW.LAVA_LASH_SPELLS), {P.LAVA_LASH, 226361, 227471})
        self.assertEqual(set(re.findall(r"RegisterSpellScript\((\w+)\);", SCRIPT.read_text())),
                         {name for _, name in expected})

    def test_the_lash_spends_super_hot_before_its_hits(self):
        # W6 review finding 4: Super Hot goes at OnCast (before the hits), so one a Fire crit grants during the
        # lash's hits stays; Super Heated comes at AfterCast, after the hits.
        text = SCRIPT.read_text()
        on_cast = re.search(r"void HandleOnCast\(\)\s*\{(.*?)\n    \}", text, re.S).group(1)
        after_cast = re.search(r"void HandleAfterCast\(\)\s*\{(.*?)\n    \}", text, re.S).group(1)
        self.assertIn("SpendSuperHot", on_cast)
        self.assertNotIn("SpendSuperHot", after_cast)
        self.assertIn("GrantSuperHeated", after_cast)

    def test_the_clauses_key_ability_first(self):
        (enchant,) = P.ENCHANTS
        patch, super_hot = enchant.clauses
        self.assertEqual(patch.requires, T.all_of(P.LAVA_LASH))
        self.assertEqual(super_hot.requires, T.all_of(P.LAVA_LASH, T.any_of(*P.FIRE_SPELLS)))
        for clause in enchant.clauses:
            self.assertLessEqual(len(clause.text), 550)
            self.assertNotIn("Requires", clause.text)
            self.assertIn("Ice Lash and Lava Sweep count as Lava Lash", clause.text)
        self.assertIn("Fire Nova", patch.text)
        self.assertIn("Flametongue Attack", super_hot.text)

    def test_the_texts_fit_and_use_us_spelling(self):
        for spell in self.spells.values():
            for column in ("Description_Lang_enUS", "AuraDescription_Lang_enUS"):
                text = self.raw(spell, column) or ""
                self.assertLessEqual(len(text), 550 if column.startswith("Aura") else 10000, (spell["id"], column))
                self.assertIsNone(re.search(r"colour|armour|defence", text, re.I), spell["id"])

    def test_the_icons(self):
        icons = [self.spells[s]["spell_icon_id"] for s in (FIRST, FIRST + 1, FIRST + 2, FIRST + 3)]
        self.assertEqual(len(set(icons)), 4)
        self.assertNotIn(ICE_LANCE_ICON, icons)
        self.assertNotIn(1, icons)

    @unittest.skipUnless(SPELL_ICON_DBC.exists(), "the full SpellIcon.dbc is in the main checkout")
    def test_the_enchant_texture_is_its_icon(self):
        data = SPELL_ICON_DBC.read_bytes()
        _magic, count, _fields, size, _strings = struct.unpack("<4s4I", data[:20])
        strings = data[20 + count * size:]
        names = {}
        for index in range(count):
            icon_id, offset = struct.unpack("<2I", data[20 + index * size:28 + index * size])
            names[icon_id] = strings[offset:strings.index(b"\0", offset)].decode()
        self.assertEqual(names[P.ICON].lower(), P.TEXTURE.lower())
        self.assertEqual(self.spells[FIRST]["spell_icon_id"], P.ICON)

    def test_lints(self):
        entries = list(self.reg.spells)
        self.assertEqual(lint.check_zero_range_unit_target(entries), [])
        self.assertEqual(lint.check_range_on_nonself_helpers(entries), [])
        self.assertEqual(lint.check_potency_defense_type(entries, set()), [])
        self.assertEqual(lint.check_custom_equipped_item_class(entries), [])
        self.assertEqual(lint.check_spell_proc_rows(list(self.reg.spell_procs), {}, allow={}), [])


if __name__ == "__main__":
    unittest.main()
