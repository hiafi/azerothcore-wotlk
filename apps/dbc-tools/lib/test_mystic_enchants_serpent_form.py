"""
Classless enchants W11, Serpent Form: the spells `source/world/mystic_enchants_serpent_form.py` declares and the
definition `lib/mystic_enchants_w11/serpent_form.py`. The rules every enchant keeps are `lib/test_mystic_enchants.py`.
"""

from __future__ import annotations

import re
import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
REPO_ROOT = TOOL_ROOT.parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import dbcfmt, lint, source, spell_tables, state  # noqa: E402
from lib import test_id_blocks as id_blocks  # noqa: E402
from lib import mystic_enchants_kit as kit  # noqa: E402
from lib import mystic_enchants_types as T  # noqa: E402
from lib.dsl import registry  # noqa: E402
from lib.mystic_enchants_w11 import serpent_form as P  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_serpent_form.py"
FIRST, LAST = 228260, 228279
CORE = REPO_ROOT / "src" / "server"
HEADER = CORE / "game" / "Entities" / "Player" / "EnchantSerpentForm.h"
SCRIPT = CORE / "scripts" / "Custom" / "custom_enchant_serpent_form.cpp"
DRUID_MECHANICS = CORE / "game" / "Entities" / "Unit" / "DruidMechanics.cpp"
UNIT = CORE / "game" / "Entities" / "Unit" / "Unit.cpp"
DRUID_HOOKS = CORE / "scripts" / "Spells" / "druid_hooks.cpp"
DRUID_FERAL = CORE / "scripts" / "Spells" / "spell_druid_feral.cpp"

NATURE_MASK = 8
DO_NOT_RESET_COMBAT_TIMERS = 0x20000
# Each ability and the cat ability it counts as.
TWINS = {P.SPELL_SERPENT_STRIKE: P.SHRED, P.SPELL_PUNCTURE: P.RAKE, P.SPELL_SERPENT_VENOM: P.RIP,
         P.SPELL_VENOMOUS_FURY: P.FEROCIOUS_BITE}
LIVE = spell_tables.dsl_live_data(
    state.load_stock_rows(dbcfmt.TALENT), spell_tables.load_live_item_template_rows,
    lambda: state.load_existing_rows(dbcfmt.SKILLLINEABILITY), lambda: state.load_stock_rows(dbcfmt.CHRCLASSES),
    lambda: state.load_stock_rows(dbcfmt.SKILLLINEABILITY))


def load_package(name: str):
    return registry.load_class_package(
        TOOL_ROOT / "source" / "classes" / name, ids_cfg=IDS, trainer_index=id_blocks._AnyTrainer(),
        existing_group_ids=id_blocks._AnySet(), existing_creature_rows=id_blocks._AnyRows(),
        shapeshift_index=state.load_stock_rows(dbcfmt.SPELLSHAPESHIFTFORM), live_data=LIVE,
        creature_columns=spell_tables.CREATURE_TEMPLATE_COLUMNS,
        creature_defaults=spell_tables.CREATURE_TEMPLATE_DEFAULTS)


class SerpentFormTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = registry.load_class_file(SOURCE, ids_cfg=IDS, existing_group_ids=id_blocks._AnySet())
        cls.spells = {s["id"]: s for s in cls.reg.spells}
        cls.scripts = {(row["spell_id"], row["ScriptName"]) for row in cls.reg.spell_script_names}
        druid, rogue = load_package("druid"), load_package("rogue")
        cls.originals = {s["id"]: s for s in (*druid.spells, *rogue.spells)
                         if s["id"] in (*TWINS.values(), P.INSTANT_POISON)}
        cls.original_scripts = {(row["spell_id"], row["ScriptName"]) for row in druid.spell_script_names}
        cls.druid_groups = {(row["id"], row["spell_id"]) for row in druid.spell_groups}

    def raw(self, spell_id: int, column: str):
        return self.spells[spell_id]["raw_overrides"].get(column, 0)

    def effect(self, spell_id: int, index: int = 1):
        return self.spells[spell_id].get(f"effect{index}")

    def test_the_ids(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual((enchant.id, enchant.aura, enchant.item), (97, FIRST, 79310))
        self.assertEqual(P.SPELL_SERPENT_FORM_AURA, FIRST)

    def test_every_spell_is_in_the_block(self):
        self.assertIn(FIRST, self.spells)
        for spell_id in self.spells:
            self.assertTrue(FIRST <= spell_id <= LAST, spell_id)
        self.assertEqual(sorted(self.spells), list(range(FIRST, FIRST + 9)))

    def test_the_header_mirrors_the_ids_and_numbers(self):
        header = HEADER.read_text()
        for name in ("SPELL_SERPENT_FORM_AURA", "SPELL_SERPENT_FORM", "SPELL_POISONOUS_STRIKE", "SPELL_SERPENT_STRIKE",
                     "SPELL_PUNCTURE", "SPELL_SERPENT_VENOM", "SPELL_VENOMOUS_FURY", "SPELL_VENOMOUS_FURY_SPLASH",
                     "SPELL_VENOMOUS_FURY_BURST"):
            self.assertRegex(header, rf"\b{name}\s*=\s*{getattr(P, name)},", name)
        for name, value in (("SPLASH_PCT", f"{P.SPLASH_PCT:.1f}f"), ("BURST_PCT", f"{P.BURST_PCT:.1f}f"),
                            ("SPLASH_TARGETS", P.SPLASH_TARGETS), ("SPLASH_RADIUS", f"{P.SPLASH_RADIUS_YARDS:.1f}f")):
            self.assertIn(f"{name} = {value};", header)

    def test_the_abilities_keep_their_originals_numbers(self):
        for twin_id, original_id in TWINS.items():
            twin, original = self.spells[twin_id], self.originals[original_id]
            with self.subTest(twin["name"]):
                for index in (1, 2, 3):     # the potency, the bleed mechanics, the combo point
                    self.assertEqual(twin.get(f"effect{index}"), original.get(f"effect{index}"), index)
                for column in ("power_type", "range_yards", "mechanic", "duration_ms", "cooldown_ms", "attributes"):
                    self.assertEqual(twin.get(column), original.get(column), column)
                skipped = {"ShapeshiftMask", "AttributesEx2", "CasterAuraSpell"}
                columns = {c for c in (*twin["raw_overrides"], *original["raw_overrides"])
                           if c not in skipped and "_Lang_" not in c and not c.startswith("EffectChainAmplitude")}
                for column in sorted(columns):
                    default = 101 if column == "ProcChance" else 0
                    self.assertEqual(twin["raw_overrides"].get(column, default),
                                     original["raw_overrides"].get(column, default), column)
        # Percent of the bite per extra point of energy.
        self.assertEqual(self.raw(P.SPELL_VENOMOUS_FURY, "EffectChainAmplitude_1"),
                         self.originals[P.FEROCIOUS_BITE]["raw_overrides"]["EffectChainAmplitude_1"])

    def test_what_differs_from_the_originals(self):
        self.assertEqual({i: self.spells[i]["mana_cost"] for i in TWINS}, {
            P.SPELL_SERPENT_STRIKE: 45, P.SPELL_PUNCTURE: 35, P.SPELL_SERPENT_VENOM: 30, P.SPELL_VENOMOUS_FURY: 35})
        for twin_id, original_id in TWINS.items():
            self.assertEqual(int(self.spells[twin_id]["school"]), NATURE_MASK, twin_id)
            self.assertFalse(self.raw(twin_id, "ShapeshiftMask"), twin_id)
            self.assertEqual(self.raw(twin_id, "CasterAuraSpell"), P.SPELL_SERPENT_FORM, twin_id)
            self.assertEqual(self.raw(twin_id, "AttributesEx2"),
                             self.originals[original_id]["raw_overrides"].get("AttributesEx2", 0)
                             | DO_NOT_RESET_COMBAT_TIMERS, twin_id)

    def test_the_tooltip_terms_per_combo_point(self):
        for twin_id, original_id in ((P.SPELL_SERPENT_VENOM, P.RIP), (P.SPELL_VENOMOUS_FURY, P.FEROCIOUS_BITE)):
            twin = re.findall(r"\$\{[^}]*\}", self.raw(twin_id, "Description_Lang_enUS"))
            original = self.originals[original_id]["raw_overrides"]["Description_Lang_enUS"]
            self.assertEqual(twin, re.findall(r"\$\{[^}]*\}", original), twin_id)
            self.assertTrue(twin)
        for twin_id in TWINS:
            self.assertIn("Requires Serpent Form.", self.raw(twin_id, "Description_Lang_enUS"))

    def test_the_abilities_count_as_their_originals(self):
        self.assertEqual({(a.spell, a.original) for a in P.ADDED_SPELLS},
                         {*TWINS.items(), (P.SPELL_SERPENT_FORM, P.CAT_FORM),
                          (P.SPELL_POISONOUS_STRIKE, P.INSTANT_POISON)})
        self.assertEqual({a.spell for a in P.ADDED_SPELLS if a.taught}, {*TWINS, P.SPELL_SERPENT_FORM})
        lines = {(row["spell_id"], row["skill_line"]) for row in self.reg.skill_line_abilities}
        for twin_id, original_id in TWINS.items():
            self.assertIn((twin_id, kit.LINE_DRUID_FERAL), lines)
            originals = {name for spell_id, name in self.original_scripts if spell_id == original_id}
            twins = {name for spell_id, name in self.scripts if spell_id == twin_id}
            self.assertTrue(originals)
            self.assertLessEqual(originals, twins, twin_id)
            self.assertIn("spell_custom_serpent_form_ability", twins)

    def test_the_shared_places(self):
        self.assertIn((P.GROUP_RIP, P.RIP), self.druid_groups)
        self.assertIn((P.GROUP_RIP, P.PRIMAL_WRATH), self.druid_groups)
        self.assertEqual({(row["id"], row["spell_id"]) for row in self.reg.spell_groups}, {
            (P.GROUP_RIP, P.SPELL_SERPENT_VENOM), (P.GROUP_RAKE, P.RAKE), (P.GROUP_RAKE, P.SPELL_PUNCTURE)})
        self.assertEqual([(r["group_id"], r["stack_rule"]) for r in self.reg.spell_group_rules], [(P.GROUP_RAKE, 2)])

    def test_the_feral_sites_accept_the_twins(self):
        # No site may name Rip's aura or Shred's id alone again.
        for path, count in ((DRUID_MECHANICS, 1), (DRUID_HOOKS, 1), (DRUID_FERAL, 1)):
            text = path.read_text()
            self.assertEqual(len(re.findall(r"OwnAuraIdCountingAs\([^;{]*?SPELL_RIP\)", text)), count, path.name)
            self.assertNotRegex(text, r"(HasAura|GetAura)\((Druid::)?SPELL_RIP\b", path.name)
        text = DRUID_MECHANICS.read_text()
        self.assertIn("MysticEnchants::OriginalOf(id) == SPELL_SHRED", text)
        self.assertNotRegex(text, r"\bid == SPELL_SHRED")
        self.assertEqual(text.count("SerpentForm::IsSerpentAbility(spellInfo->Id)"), 1)
        self.assertIn("spellId = MysticEnchants::OriginalOf(spell->m_spellInfo->Id);", DRUID_HOOKS.read_text())

    def test_the_druids_physical_bonuses_are_wired_once(self):
        # The done bonuses in one factor (hits, ticks and the splash's share all read it), the crit damage at each of
        # the two places a crit is sized. One call more doubles a bonus, one less drops it.
        self.assertEqual(DRUID_MECHANICS.read_text().count("SerpentForm::PhysicalDoneMultiplier("), 1)
        text = UNIT.read_text()
        self.assertEqual(text.count("SerpentForm::CritDamageBonusPct("), 2)
        for function in ("void Unit::CalculateSpellDamageTaken(", "uint32 Unit::SpellCriticalDamageBonus("):
            body = text.split(function, 1)[1].split("\n}\n", 1)[0]
            self.assertEqual(body.count("SerpentForm::CritDamageBonusPct("), 1, function)

    def test_the_taken_modifiers_are_applied_once(self):
        # The two derived hits ignore the target's modifiers in the core: the scripts put them on, through one function
        # each (EnchantSerpentFormDamageTest.cpp has the numbers).
        # The burst takes Executioner once (EnchantSerpentFormDamageTest cannot reach it).
        burst = HEADER.with_suffix(".cpp").read_text().split("int32 BurstHit(", 1)[1].split("\n    }\n", 1)[0]
        self.assertEqual(burst.count("Rogue::GetHealthClauseMultiplier(caster, victim, poisonInfo)"), 1)
        self.assertEqual(burst.count("SpellDamageBonusTaken("), 1)
        text = SCRIPT.read_text()
        self.assertNotIn("SpellDamageBonusTaken", text)
        for call in ("SerpentForm::NeutralHitOn(", "SerpentForm::SplashHit(", "SerpentForm::BurstHit("):
            self.assertEqual(text.count(call), 1, call)

    def test_serpent_strike_promises_no_bleed_bonus(self):
        # As the live Shred, it has no bleed mechanic and takes no Mangle.
        self.assertNotIn("Bleed", self.raw(P.SPELL_SERPENT_STRIKE, "Description_Lang_enUS"))

    def test_poisonous_strikes(self):
        instant = self.originals[P.INSTANT_POISON]
        (effect,) = self.spells[P.SPELL_POISONOUS_STRIKE]["_spell"].effects
        self.assertEqual((effect.ap_potency, effect.sp_potency), (8.0, 2.0))
        self.assertEqual(effect.time_basis_ms, instant["_spell"].effects[0].time_basis_ms)
        for column in ("SpellClassSet", "SpellClassMask_1", "SpellClassMask_2", "SpellClassMask_3", "DefenseType",
                       "SpellLevel", "SpellVisualID_1"):
            self.assertEqual(self.raw(P.SPELL_POISONOUS_STRIKE, column), instant["raw_overrides"].get(column, 0),
                             column)
        (proc,) = self.reg.spell_procs
        self.assertEqual((proc["SpellId"], proc["ProcFlags"], proc["HitMask"], proc["Chance"]),
                         (FIRST, 0x4, 0x443, 100))
        self.assertEqual(self.raw(FIRST, "ProcTypeMask"), 0x4)

    def test_the_two_derived_hits(self):
        for spell_id in (P.SPELL_VENOMOUS_FURY_SPLASH, P.SPELL_VENOMOUS_FURY_BURST):
            effect = self.effect(spell_id)
            self.assertEqual((effect["base_points"], effect["die_sides"]), (0, 0), spell_id)
            self.assertTrue(self.raw(spell_id, "AttributesEx3") & kit.ATTR3_SUPPRESS_CASTER_PROCS, spell_id)
            self.assertFalse(self.raw(spell_id, "SpellClassSet"), spell_id)
            self.assertFalse(self.raw(spell_id, "AttributesEx"), spell_id)      # no finisher bit: spends no points
        # The splash rolls its own hit and crit; the burst neither misses nor crits.
        splash, burst = P.SPELL_VENOMOUS_FURY_SPLASH, P.SPELL_VENOMOUS_FURY_BURST
        self.assertFalse(self.raw(splash, "AttributesEx3") & kit.ATTR3_ALWAYS_HIT)
        self.assertFalse(self.raw(splash, "AttributesEx2") & kit.ATTR2_CANT_CRIT)
        self.assertTrue(self.raw(burst, "AttributesEx3") & kit.ATTR3_ALWAYS_HIT)
        self.assertTrue(self.raw(burst, "AttributesEx3") & kit.ATTR3_IGNORE_CASTER_MODIFIERS)
        self.assertTrue(self.raw(burst, "AttributesEx2") & kit.ATTR2_CANT_CRIT)

    def test_the_scripts_are_registered(self):
        text = SCRIPT.read_text()
        names = {name for _id, name in self.scripts if name.startswith("spell_custom_serpent_form")}
        self.assertEqual(len(names), 5)
        for name in names:
            self.assertIn(f"RegisterSpellScript({name});", text)

    def test_the_clause(self):
        (enchant,) = P.ENCHANTS
        (clause,) = enchant.clauses
        self.assertEqual(clause.requires, T.all_of(P.CAT_FORM))
        self.assertIn(f"CLAUSE_FORM = {P.CLAUSE_FORM},", HEADER.read_text())

    def test_the_icons_differ(self):
        icons = [self.spells[i]["spell_icon_id"] for i in (P.SPELL_SERPENT_FORM, P.SPELL_POISONOUS_STRIKE, *TWINS)]
        self.assertEqual(len(set(icons)), len(icons))

    def test_lints(self):
        entries = list(self.reg.spells)
        self.assertEqual(lint.check_zero_range_unit_target(entries), [])
        self.assertEqual(lint.check_range_on_nonself_helpers(entries), [])
        self.assertEqual(lint.check_potency_defense_type(entries, set()), [])
        self.assertEqual(lint.check_custom_equipped_item_class(entries), [])


if __name__ == "__main__":
    unittest.main()
