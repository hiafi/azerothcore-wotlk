"""lib/update_hash.py, check_pending.py's RE-APPLY (hash changed) listing and trial_import.py: no live DB.

Rows come from fake `updates` maps and temporary SQL files; the mysql client is never started.
"""

from __future__ import annotations

import gzip
import hashlib
import shutil
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

import check_pending  # noqa: E402
import trial_import  # noqa: E402
from lib import drop_guard, trial_account, update_hash  # noqa: E402

TEXT = "DELETE FROM `creature_template` WHERE `entry` = 900001;\n"


def sha(data: bytes) -> str:
    return hashlib.sha1(data).hexdigest().upper()


class TmpCase(unittest.TestCase):
    def setUp(self):
        self.tmp = Path(tempfile.mkdtemp())
        self.addCleanup(shutil.rmtree, self.tmp)

    def write(self, name: str, text: str = TEXT, directory: Path | None = None) -> Path:
        path = (directory or self.tmp) / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(text.encode())
        return path


class UpdateHashTest(TmpCase):
    def test_file_hash_is_upper_case_sha1_of_the_bytes(self):
        path = self.write("a.sql", "x\r\ny\n")  # CRLF kept: DBUpdater hashes the bytes
        self.assertEqual(update_hash.file_hash(path), sha(b"x\r\ny\n"))
        self.assertEqual(update_hash.file_hash(path), update_hash.file_hash(path).upper())

    def test_parse_updates(self):
        text = "a.sql\tabc123\nb.sql\t\nc.sql\nd.sql\tFF00\r\n"
        self.assertEqual(update_hash.parse_updates(text),  # as stored: DBUpdater compares exactly
                         {"a.sql": "abc123", "b.sql": "", "c.sql": "", "d.sql": "FF00"})

    def test_changed_lists_only_a_name_with_a_different_hash(self):
        same, diff = self.write("same.sql"), self.write("diff.sql", TEXT + "-- edited\n")
        new, rehash = self.write("new.sql"), self.write("rehash.sql")
        applied = {"same.sql": sha(TEXT.encode()), "diff.sql": sha(TEXT.encode()), "rehash.sql": ""}
        found = update_hash.changed([same, diff, new, rehash], applied, "world")
        self.assertEqual([c.path.name for c in found], ["diff.sql"])  # new: not applied; rehash: empty hash
        self.assertEqual(found[0].live_hash, sha(TEXT.encode()))
        self.assertEqual(found[0].file_hash, sha((TEXT + "-- edited\n").encode()))
        self.assertEqual(found[0].line(), f"RE-APPLY (hash changed): world: diff.sql (live {sha(TEXT.encode())[:7]} "
                                          f"-> file {found[0].file_hash[:7]}): DBUpdater re-runs it whole at import")

    def test_a_lowercase_live_hash_is_a_change(self):
        path = self.write("low.sql")
        found = update_hash.changed([path], {"low.sql": sha(TEXT.encode()).lower()})
        self.assertEqual([c.path.name for c in found], ["low.sql"])  # DBUpdater: std::string != , so it re-applies
        self.assertEqual(update_hash.changed([path], {"low.sql": sha(TEXT.encode())}), [])

    def test_module_sql_is_included_and_labeled(self):
        modules = self.tmp / "modules"
        module_file = self.write("m.sql", "edited", modules / "mod-x" / "data" / "sql" / "db-world")
        with mock.patch.object(update_hash.trainer_state, "MODULES_DIR", modules):
            self.assertTrue(update_hash.is_module_file(module_file))
            found = update_hash.changed([module_file], {"m.sql": "AA"}, "world")
            self.assertFalse(update_hash.is_module_file(self.write("p.sql")))
        self.assertEqual([(c.path.name, c.module) for c in found], [("m.sql", True)])
        self.assertIn("RE-APPLY (hash changed, module: re-applies after the next image rebuild): world: m.sql",
                      found[0].line())

    def test_module_files_of_characters_and_auth(self):
        modules = self.tmp / "modules"
        chars = self.write("c.sql", TEXT, modules / "mod-x" / "data" / "sql" / "db-characters" / "base")
        self.write("w.sql", TEXT, modules / "mod-x" / "data" / "sql" / "db-world")
        auth = self.write("a.sql", TEXT, modules / "mod-y" / "data" / "sql" / "db-auth")
        with mock.patch.object(update_hash.trainer_state, "MODULES_DIR", modules):
            self.assertEqual(update_hash.module_files("characters"), [chars])
            self.assertEqual(update_hash.module_files("auth"), [auth])

    def test_database_names_follow_the_environment(self):
        with mock.patch.dict("os.environ", {"DBC_TOOLS_CHARACTERS_DB": "chars_x"}):
            self.assertEqual(update_hash.database_name("characters"), "chars_x")
        with mock.patch.dict("os.environ", clear=True):
            self.assertEqual(update_hash.database_name("auth"), "acore_auth")
            self.assertEqual(update_hash.database_name("world"), "acore_world")


class CheckPendingHashTest(TmpCase):
    def run_check(self, world: dict[str, str], applied, chars=None, default_dirs=False, argv_extra=(), live=None,
                  writers: dict[str, str] | None = None):
        """check_pending.run over `world` files in a temp pending dir; `applied` is the world updates map (or set).
        `writers` are already-applied files (name -> text) that the SQL history also holds; `live` the live ids."""
        pending = self.tmp / "pending_db_world"
        paths = [self.write(n, t, pending) for n, t in {**(writers or {}), **world}.items()]
        paths.sort(key=lambda p: p.name)
        lines: list[str] = []
        char_files = [self.write("rev_char_1.sql", TEXT, self.tmp / "pending_db_characters")] if chars else []

        def pending_files(db, pending_dir=None):
            return paths if db == "world" else char_files

        live_ids = live or {}
        if isinstance(applied, dict):
            applied = {**{n: sha(t.encode()) for n, t in (writers or {}).items()}, **applied}
        with mock.patch.object(update_hash, "pending_files", pending_files), \
                mock.patch.object(check_pending.trainer_state, "update_files", lambda pending_dir=None: paths), \
                mock.patch.object(check_pending.trainer_state, "second_pass_files", lambda pending_dir=None: paths), \
                mock.patch.object(drop_guard, "BASE_SQL_DIR", self.tmp / "base"):
            argv = ([] if default_dirs else ["--pending-dir", str(pending)]) + list(argv_extra)
            code = check_pending.run(
                argv, command=["mysql"], applied_reader=lambda: applied, out=lines.append,
                live_reader=lambda c, tables, ids_cfg: {t: set(live_ids.get(t, ())) for t in tables},
                rows_reader=lambda c, table, ids: {i: {"ID": str(i), "Attributes": "1"} for i in ids},
                hashes_reader=(lambda db: chars) if chars is not None else None,
            )
        return code, "\n".join(lines)

    def test_a_changed_applied_file_is_listed_and_judged_not_nothing_to_check(self):
        code, text = self.run_check({"rev_a.sql": TEXT + "-- v2\n", "rev_b.sql": TEXT},
                                    {"rev_a.sql": sha(TEXT.encode()), "rev_b.sql": sha(TEXT.encode())})
        self.assertEqual(code, 0, text)
        self.assertIn("RE-APPLY (hash changed): world: rev_a.sql", text)
        self.assertNotIn("world: rev_b.sql", text)
        self.assertIn("1 world file(s) RE-APPLY (hash changed): judged below", text)
        self.assertNotIn("nothing to check", text)
        self.assertIn("check-pending: ok, no unapplied pending file", text)  # judged, nothing wrong with it

    def test_nothing_changed_says_so(self):
        code, text = self.run_check({"rev_a.sql": TEXT}, {"rev_a.sql": sha(TEXT.encode())})
        self.assertEqual(code, 0)
        self.assertNotIn("RE-APPLY", text)
        self.assertIn("no applied pending file changed hash (world)", text)
        self.assertIn("nothing to check", text)

    def test_a_name_only_reader_skips_the_hash_test(self):
        code, text = self.run_check({"rev_a.sql": TEXT + "-- v2\n"}, {"rev_a.sql"})
        self.assertEqual(code, 0)
        self.assertNotIn("RE-APPLY", text)
        self.assertNotIn("no applied pending file changed hash", text)

    def test_unapplied_files_are_still_counted_separately(self):
        code, text = self.run_check({"rev_a.sql": TEXT + "-- v2\n", "rev_new.sql": TEXT},
                                    {"rev_a.sql": sha(TEXT.encode())})
        self.assertIn("RE-APPLY (hash changed): world: rev_a.sql", text)
        self.assertIn("1 pending file(s) not applied live: rev_new.sql", text)

    DELETE = "DELETE FROM `spell_dbc` WHERE `ID` BETWEEN 205200 AND 205399;\n"
    WRITER = "INSERT INTO `spell_dbc` (`ID`, `Attributes`) VALUES\n(205282, 1);\n"

    def test_a_re_applied_delete_of_a_row_only_its_old_version_wrote_is_refused(self):
        old = self.DELETE + self.WRITER
        code, text = self.run_check({"rev_300.sql": self.DELETE + "-- v2\n"},
                                    {"rev_300.sql": sha(old.encode())}, live={"spell_dbc": {205282}})
        self.assertEqual(code, 1, text)
        self.assertIn("rev_300.sql: spell_dbc", text)
        self.assertIn("a re-applied file: its earlier version", text)  # its own old content is not a writer
        self.assertNotIn("nothing to check", text)

    def test_a_re_applied_delete_of_a_row_another_file_wrote_is_this_checkouts_own_change(self):
        code, text = self.run_check(
            {"rev_300.sql": self.DELETE + "-- v2\n"}, {"rev_300.sql": sha(b"old")},
            live={"spell_dbc": {205282}}, writers={"rev_100.sql": self.WRITER})
        self.assertEqual(code, 0, text)
        self.assertIn("deleting 1 live row(s)", text)

    def test_a_re_applied_delete_of_a_row_written_after_it_is_a_stale_rev(self):
        code, text = self.run_check(
            {"rev_100.sql": self.DELETE + "-- v2\n"}, {"rev_100.sql": sha(b"old")},
            live={"spell_dbc": {205282}}, writers={"rev_200.sql": self.WRITER})
        self.assertEqual(code, 1, text)
        self.assertIn("written by rev_200.sql, which is applied after rev_100.sql", text)

    def test_characters_dir_is_tested_against_its_own_table_and_needs_manual_review(self):
        code, text = self.run_check({"rev_a.sql": TEXT}, {"rev_a.sql": sha(TEXT.encode())},
                                    chars={"rev_char_1.sql": "0" * 40}, default_dirs=True)
        self.assertIn("RE-APPLY (hash changed): characters: rev_char_1.sql", text)
        self.assertNotIn("world: rev_a.sql", text)
        self.assertIn("RE-APPLY needs manual review", text)
        self.assertEqual(code, 1)
        code, text = self.run_check({"rev_a.sql": TEXT}, {"rev_a.sql": sha(TEXT.encode())},
                                    chars={"rev_char_1.sql": "0" * 40}, default_dirs=True, argv_extra=["--allow-drop"])
        self.assertEqual(code, 0, text)

    def test_unreadable_characters_table_warns_and_goes_on(self):
        def boom(db):
            raise drop_guard.GuardError("mysql failed (1)")
        pending = self.tmp / "p"
        path = self.write("rev_a.sql", TEXT, pending)
        char = self.write("rev_c.sql", TEXT, self.tmp / "c")
        lines: list[str] = []
        with mock.patch.object(update_hash, "pending_files", lambda db, d=None: [path] if db == "world" else [char]):
            check_pending._report_hash_changes(["mysql"], {"rev_a.sql": sha(TEXT.encode())}, pending, True, boom,
                                               lines.append)
        text = "\n".join(lines)
        self.assertIn("WARNING: check-pending: could not read the characters `updates` table", text)
        self.assertIn("no applied pending file changed hash (world)", text)


class TrialImportTest(TmpCase):
    def test_files_to_apply_takes_unapplied_and_hash_changed_in_order(self):
        a, b, c = (self.write("rev_a.sql"), self.write("rev_b.sql", TEXT + "-- v2\n"), self.write("rev_c.sql"))
        applied = {"rev_a.sql": sha(TEXT.encode()), "rev_b.sql": sha(TEXT.encode())}
        todo, changes, renames = trial_import.files_to_apply([], [a, b, c], applied)
        self.assertEqual([p.name for p in todo], ["rev_b.sql", "rev_c.sql"])
        self.assertEqual([x.path.name for x in changes], ["rev_b.sql"])
        self.assertEqual(renames, {})
        self.assertEqual(trial_import.summary(todo, changes),
                         "2 file(s) to apply (1 re-applied, hash changed: rev_b.sql): rev_b.sql, rev_c.sql")
        self.assertEqual(trial_import.summary([], []), "0 file(s) to apply (0 re-applied, hash changed: none): none")

    def test_pass_one_runs_before_pass_two(self):
        released, pending = self.write("2026_12_01_00.sql", TEXT + "-- r\n"), self.write("rev_a.sql")
        todo, _changes, _renames = trial_import.files_to_apply([released], [pending], {})
        self.assertEqual([p.name for p in todo], ["2026_12_01_00.sql", "rev_a.sql"])

    def test_a_file_matching_an_applied_hash_under_another_name_is_a_rename(self):
        moved, other = self.write("2026_12_01_00.sql"), self.write("rev_b.sql", TEXT + "-- b\n")
        applied = {"rev_old_name.sql": sha(TEXT.encode())}
        todo, _changes, renames = trial_import.files_to_apply([moved], [other], applied)
        self.assertEqual([p.name for p in todo], ["rev_b.sql"])
        self.assertEqual(renames, {moved: "rev_old_name.sql"})
        self.assertIn("1 renamed, not run: 2026_12_01_00.sql (was rev_old_name.sql)",
                      trial_import.summary(todo, [], renames))
        # the old file is still on disk: DBUpdater warns and treats the new one as a new file
        old = self.write("rev_old_name.sql")
        todo, _c, renames = trial_import.files_to_apply([moved], [old], {"rev_old_name.sql": sha(TEXT.encode())})
        self.assertEqual([p.name for p in todo], ["2026_12_01_00.sql"])
        self.assertEqual(renames, {})

    def test_schema_names(self):
        self.assertEqual(trial_import.check_schema("trial"), "trial")
        self.assertEqual(trial_import.check_schema("trial_wc"), "trial_wc")
        for bad in ("wc_trial", "scratch_compare", "acore_world", "ACORE_AUTH", "acore_anything", "mysql", "sys", "a-b",
                    "", "x;DROP", "a b"):
            with self.subTest(bad=bad), self.assertRaises(trial_import.TrialError):
                trial_import.check_schema(bad)


class TrialScanTest(TmpCase):
    SCHEMAS = {"acore_world", "acore_playerbots", "mysql", "scratch_compare", "trial"}

    def refused(self, text: str, schemas=SCHEMAS):
        with self.assertRaises(trial_import.TrialError):
            trial_import.scan_bytes(("SELECT 1;\n" + text).encode(), "f.sql", schemas=schemas)

    def test_refused_statements(self):
        for text in ("USE acore_world;\n", "  use `acore_world`;\n", "/*!40000 USE x */;\n",
                     "CREATE DATABASE IF NOT EXISTS `acore_world`;\n", "drop schema x;\n", "ALTER DATABASE x;\n",
                     "INSERT INTO `acore_world`.`creature` VALUES (1);\n",
                     "UPDATE acore_characters.characters SET a=1;\n",
                     "DELETE FROM ACORE_AUTH . account;\n",
                     "SET GLOBAL max_connections = 1;\n", "SET @@GLOBAL.sql_mode = '';\n", "GRANT ALL ON *.* TO x;\n",
                     "CREATE USER x;\n", "PREPARE s FROM @q;\n"):
            with self.subTest(text=text):
                self.refused(text)

    def test_the_forms_the_review_listed(self):
        for text in ("USE`acore_world`;\n", "SELECT 1; /*!40101 USE acore_world */;\n", "/*!USE`acore_world`*/;\n",
                     "SELECT 1; USE acore_world;\n", "/* x */ USE acore_world;\n",
                     "DROP/**/DATABASE acore_world;\n", "DROP /* x */ DATABASE acore_world;\n",
                     "DROP\nDATABASE acore_world;\n",
                     "DELETE FROM `acore_world`/**/.`creature`;\n", "DELETE FROM acore_world /* */ . creature;\n",
                     "DELETE FROM acore_world./**/creature;\n",
                     "SET @s=CONCAT('DELETE FROM acore','_world.creature'); PREPARE s FROM @s; EXECUTE s;\n"):
            with self.subTest(text=text):
                self.refused(text)

    def test_qualified_names_come_from_the_servers_schema_list(self):
        self.refused("DELETE FROM acore_playerbots.playerbots_random_bots;\n")
        self.refused("UPDATE mysql.user SET a = 1;\n")
        self.refused("DELETE FROM scratch_compare.t;\n")
        trial_import.scan_bytes(b"DELETE FROM acore_playerbots.t;\n", "f.sql", schemas={"acore_world"})  # not a schema
        # the scratch schema itself is not in the list handed to the scan: its own qualified names are fine
        trial_import.scan_bytes(b"DELETE FROM trial.t;\n", "f.sql", schemas=self.SCHEMAS - {"trial"})

    def test_ordinary_sql_and_dump_text_pass(self):
        text = ("-- Host: localhost    Database: acore_world\n"
                "CREATE TABLE `t` (\n  `entry` int unsigned NOT NULL COMMENT 'acore_string.entry',\n);\n"
                "INSERT INTO `item_template` VALUES (1, 'Use: Restores health. Use the thing', 'use');\n"
                "/*!40101 SET @OLD_CHARACTER_SET_CLIENT=@@CHARACTER_SET_CLIENT */;\n"
                "/* a plain comment: USE acore_world */\nUPDATE `x` SET `a` = 1 WHERE `b` = 2;\n")
        trial_import.scan_bytes(text.encode(), "f.sql", schemas=self.SCHEMAS)

    def test_prose_inside_string_literals_and_comments_is_not_a_statement(self):
        text = ("INSERT INTO `quest` VALUES (1, 'Well done; use the salve. See acore_world.x', 'a; USE b');\n"
                "-- it's fine; USE acore_world\n# PREPARE x\nSELECT 1;\n"
                "SELECT 1 FROM `INFORMATION_SCHEMA`.`COLUMNS` WHERE `TABLE_SCHEMA` = DATABASE();\n")
        trial_import.scan_bytes(text.encode(), "f.sql", schemas=self.SCHEMAS | {"information_schema"})

    def test_prepare_is_allowed_only_for_upstream_files(self):
        text = b"SET @sql = IF(1, 'ALTER TABLE `t` ADD COLUMN `c` INT', 'SELECT 1');\nPREPARE stmt FROM @sql;\n"
        self.refused(text.decode())
        trial_import.scan_bytes(text, "2026_02_18_01.sql", schemas=self.SCHEMAS, allow_prepare=True)
        with self.assertRaises(trial_import.TrialError):  # the rest still applies to them
            trial_import.scan_bytes(b"USE x;\n" + text, "u.sql", schemas=self.SCHEMAS, allow_prepare=True)

    def test_the_message_names_the_line_not_its_content(self):
        with self.assertRaises(trial_import.TrialError) as ctx:
            trial_import.scan_bytes(b"a;\n/* c\n d */\nb;\nUSE acore_world;\n", "f.sql", schemas=self.SCHEMAS)
        self.assertIn("f.sql: line 5: refusing a USE statement", str(ctx.exception))
        self.assertNotIn("acore_world", str(ctx.exception))

    def test_stream_scanner_sees_a_statement_split_across_blocks(self):
        scanner = trial_import.StreamScanner("dump", self.SCHEMAS, overlap=16)
        scanner.feed(b"INSERT INTO `t` VALUES (1);\n" * 3 + b"DROP\n")
        with self.assertRaises(trial_import.TrialError) as ctx:
            scanner.feed(b"DATABASE acore_world;\n")
        self.assertIn("dump: line 4: refusing CREATE/ALTER/DROP DATABASE", str(ctx.exception))

    def test_line_blocks_end_on_line_ends(self):
        import io
        text = b"".join(b"line %d\n" % i for i in range(40))
        blocks = list(trial_import.line_blocks(io.BytesIO(text), block=50))
        self.assertEqual(b"".join(blocks), text)
        self.assertTrue(all(b.endswith(b"\n") for b in blocks))
        self.assertEqual(list(trial_import.line_blocks(io.BytesIO(b"no newline"), block=4)), [b"no newline"])


CREDS = {"user": "trial_import", "password": "pw-secret", "host": "localhost"}


class TrialRunTest(TmpCase):
    """`main` end to end with a fake mysql client: a python script that logs its argv (after the log path), whether the
    password reached it through MYSQL_PWD, and the start of its stdin. The live admin reads are mocked."""

    def setUp(self):
        super().setUp()
        self.log = self.tmp / "client.log"
        self.client = self.tmp / "client.py"
        self.client.write_text(
            "import os, sys\n"
            "data = sys.stdin.buffer.read().decode(errors='replace')\n"
            "fail = os.environ.get('FAKE_FAIL', '')\n"
            "pw = '[pw]' if os.environ.get('MYSQL_PWD') == 'pw-secret' else '[NOPW]'\n"
            "with open(sys.argv[1], 'a') as log:\n"
            "    log.write(' '.join(sys.argv[2:]) + ' ' + pw + ' | ' + data[:100].replace(chr(10), ' ') + '\\n')\n"
            "if 'SCHEMATA' in data and os.environ.get('FAKE_EXISTS'):\n"
            "    print(os.environ['FAKE_EXISTS'])\n"
            "if fail and fail in data:\n"
            "    sys.stderr.write('ERROR 1064 pw-secret broke on ' + fail); sys.exit(1)\n")
        # the live admin access path: a `mysql` word, then the root credentials that the trial client must not reuse
        self.command = [sys.executable, str(self.client), str(self.log), "mysql", "-uroot", "-prootpw"]
        self.dump = self.tmp / "d.sql.gz"
        self.dump.write_bytes(gzip.compress(b"CREATE TABLE `t` (`a` int);\n"))
        self.creds = {"v": CREDS}

    def run_main(self, argv, files, applied=None, held="", env=None, command=None, pass1=(), creds=True):
        out: list[str] = []
        missing = trial_account.AccountError(f"no restricted MySQL account is set up: {trial_account.SETUP_HINT}")
        load = mock.Mock(return_value=self.creds["v"]) if creds else mock.Mock(side_effect=missing)
        with mock.patch.object(drop_guard, "mysql_command", return_value=command or self.command), \
                mock.patch.object(trial_import.update_hash, "read_applied", return_value=applied or {}), \
                mock.patch.object(trial_import.trainer_state, "second_pass_files", return_value=files), \
                mock.patch.object(trial_import, "released_files", return_value=list(pass1)), \
                mock.patch.object(trial_account, "load", load), \
                mock.patch.object(drop_guard, "run_sql", return_value=held), \
                mock.patch.dict("os.environ", env or {}):
            code = trial_import.main(argv, out=out.append)
        return code, "\n".join(out)

    def scratch(self, extra=()) -> trial_import.Client:
        argv, env = trial_account.client(self.command, CREDS)
        return trial_import.Client(argv, env, {"pw-secret"})

    def calls(self) -> list[str]:
        return self.log.read_text().splitlines() if self.log.is_file() else []

    def test_list_is_read_only_and_needs_no_account(self):
        a = self.write("rev_a.sql", TEXT + "-- v2\n")
        code, text = self.run_main(["--list"], [a], {"rev_a.sql": sha(TEXT.encode())}, creds=False)
        self.assertEqual(code, 0)
        self.assertIn("1 file(s) to apply (1 re-applied, hash changed: rev_a.sql)", text)
        self.assertEqual(self.calls(), [])

    def test_usage_no_command_and_non_trial_schema_never_reach_mysql(self):
        for argv, command, expect in ((["--bogus"], True, "Usage"), ([], True, "Usage"),
                                      (["d.gz"], False, "no live DB command"),
                                      (["d.gz", "--schema", "acore_world"], True, "refusing a live"),
                                      (["d.gz", "--schema", "scratch_compare"], True, "starts with `trial`")):
            with self.subTest(argv=argv):
                code, text = self.run_main(argv, [self.write("rev_a.sql")], command=None if command else [])
                if not command:
                    continue
                self.assertIn(code, (1, 2))
                self.assertIn(expect, text)
                self.assertEqual(self.calls(), [])

    def test_without_the_account_it_refuses_and_names_trial_account(self):
        a = self.write("rev_a.sql")
        code, text = self.run_main([str(self.dump)], [a], creds=False)
        self.assertEqual(code, 1)
        self.assertIn("no restricted MySQL account is set up", text)
        self.assertIn("trial_account.py", text)
        self.assertEqual(self.calls(), [])  # and nothing ran as root either

    def test_a_missing_dump_stops_before_mysql(self):
        code, text = self.run_main([str(self.tmp / "nope.sql.gz")], [self.write("rev_a.sql")])
        self.assertEqual(code, 1)
        self.assertIn("no such dump file", text)
        self.assertEqual(self.calls(), [])

    def test_nothing_to_apply_skips_the_dump_and_the_schema(self):
        a = self.write("rev_a.sql")
        code, text = self.run_main([str(self.dump)], [a], {"rev_a.sql": sha(TEXT.encode())})
        self.assertEqual(code, 0)
        self.assertIn("0 file(s) to apply (0 re-applied, hash changed: none): none", text)
        self.assertIn("nothing to apply", text)
        self.assertEqual(self.calls(), [])

    def test_a_file_that_could_reach_another_schema_is_refused_before_the_create(self):
        a = self.write("rev_a.sql")
        evil = self.write("rev_evil.sql", "DELETE FROM acore_playerbots.t WHERE 1;\n")
        code, text = self.run_main([str(self.dump)], [a, evil], held="acore_playerbots\ntrial_x\n")
        self.assertEqual(code, 1)
        self.assertIn("rev_evil.sql: line 1: refusing a qualified name of another schema", text)
        self.assertEqual([c for c in self.calls() if "DROP DATABASE" in c or "CREATE DATABASE" in c], [])

    def test_a_dump_that_could_reach_a_live_schema_never_reaches_the_client(self):
        a = self.write("rev_a.sql")
        bad = self.tmp / "bad.sql.gz"
        bad.write_bytes(gzip.compress(b"CREATE TABLE `t` (`a` int);\nUSE `acore_world`;\nDROP TABLE `creature`;\n"))
        code, text = self.run_main([str(bad)], [a])
        self.assertEqual(code, 1)
        self.assertIn("dump: line 2: refusing a USE statement", text)
        self.assertIn("dropped trial", text)  # the scratch schema is cleaned up
        self.assertFalse(any("USE" in c or "DROP TABLE" in c for c in self.calls()), self.calls())

    def test_the_scanned_bytes_are_the_applied_bytes(self):
        a = self.write("rev_a.sql", "SELECT 'scanned';\n")
        real_scan = trial_import.scan_bytes

        def scan_then_swap(data, *args, **kwargs):
            real_scan(data, *args, **kwargs)
            a.write_text("USE acore_world; SELECT 'swapped';\n")  # a write run rewrites the rev after the scan

        with mock.patch.object(trial_import, "scan_bytes", scan_then_swap):
            code, text = self.run_main([str(self.dump)], [a])
        self.assertEqual(code, 0, text)
        applied = [c for c in self.calls() if "default-character-set" in c]
        self.assertEqual(len(applied), 1)
        self.assertIn("scanned", applied[0])
        self.assertNotIn("swapped", applied[0])

    def test_full_run_runs_every_scratch_call_as_the_restricted_account(self):
        a = self.write("rev_a.sql")
        code, text = self.run_main([str(self.dump), "--schema", "trial_x"], [a])
        self.assertEqual(code, 0, text)
        self.assertIn("dump loaded\nOK rev_a.sql\nALL OK\ndropped trial_x", text)
        calls = self.calls()
        self.assertEqual(len(calls), 5)  # exists check, create, dump, file, drop
        for call in calls:  # the restricted user and its password through the environment, never root
            self.assertTrue(call.startswith("mysql -utrial_import "), call)
            self.assertIn("[pw]", call)
            self.assertNotIn("-uroot", call)
            self.assertNotIn("rootpw", call)
            self.assertNotIn("pw-secret", call.split(" | ")[0])  # not on the command line
        self.assertIn("SCHEMATA", calls[0])
        self.assertIn("DROP DATABASE IF EXISTS `trial_x`; CREATE DATABASE `trial_x`;", calls[1])
        self.assertIn("--one-database trial_x [pw] | CREATE TABLE", calls[2])  # no file-only options for the dump
        self.assertIn("--default-character-set=utf8 --max-allowed-packet=1GB --one-database trial_x [pw] | DELETE",
                      calls[3])
        self.assertIn("DROP DATABASE IF EXISTS `trial_x`;", calls[4])

    def test_an_existing_schema_is_refused_unless_replace(self):
        a = self.write("rev_a.sql")
        code, text = self.run_main([str(self.dump)], [a], env={"FAKE_EXISTS": "trial"})
        self.assertEqual(code, 1)
        self.assertIn("schema trial already exists", text)
        self.assertEqual([c for c in self.calls() if "CREATE DATABASE" in c], [])
        code, text = self.run_main([str(self.dump), "--replace"], [a], env={"FAKE_EXISTS": "trial"})
        self.assertEqual(code, 0, text)

    def test_failure_names_the_file_drops_the_schema_and_redacts_the_password(self):
        a, b = self.write("rev_a.sql", "-- a\nSELECT 1;\n"), self.write("rev_b.sql", "-- b\nBOOM;\n")
        code, text = self.run_main([str(self.dump)], [a, b], env={"FAKE_FAIL": "BOOM"})
        self.assertEqual(code, 1)
        self.assertIn("ERROR: trial_import: rev_b.sql: FAILED: ERROR 1064 *** broke on BOOM", text)
        self.assertIn("OK rev_a.sql", text)
        self.assertIn("dropped trial", text)
        self.assertNotIn("pw-secret", text)
        self.assertNotIn("rootpw", text)
        self.assertIn("DROP DATABASE IF EXISTS `trial`;", self.calls()[-1])

    def test_access_denied_hints_at_the_setup_script(self):
        denied = trial_import.Client([sys.executable, "-c", "import sys; sys.stderr.write('ERROR 1045 Access denied');"
                                      " sys.exit(1)"], {}, set())
        with self.assertRaises(trial_import.TrialError) as ctx:
            trial_import._run(denied, "SELECT 1;", label="create")
        self.assertIn("trial_account.py", str(ctx.exception))

    def test_a_failing_cleanup_keeps_the_original_error(self):
        a = self.write("rev_a.sql", "BOOM;\n")
        # the exists check and create work, the file apply fails, and then the cleanup DROP fails too
        with mock.patch.object(trial_import, "_run", side_effect=["", None, trial_import.TrialError("rev_a.sql: "
                               "FAILED: first"), trial_import.TrialError("cleanup: FAILED: second")]), \
                mock.patch.object(trial_import, "_load_dump"), \
                mock.patch.object(trial_account, "load", return_value=CREDS), \
                mock.patch.object(drop_guard, "mysql_command", return_value=["mysql"]), \
                mock.patch.object(trial_import.update_hash, "read_applied", return_value={}), \
                mock.patch.object(trial_import.trainer_state, "second_pass_files", return_value=[a]), \
                mock.patch.object(trial_import, "released_files", return_value=[]), \
                mock.patch.object(drop_guard, "run_sql", return_value=""):
            out: list[str] = []
            code = trial_import.main([str(self.dump)], out=out.append)
        text = "\n".join(out)
        self.assertEqual(code, 1)
        self.assertIn("ERROR: trial_import: rev_a.sql: FAILED: first", text)
        self.assertIn("WARNING: trial_import: could not drop the scratch schema trial: cleanup: FAILED: second", text)

    def test_a_bad_gzip_stops_the_run_and_cleans_up(self):
        a = self.write("rev_a.sql")
        plain = self.tmp / "plain.sql.gz"
        plain.write_text("not gzip")
        code, text = self.run_main([str(plain)], [a])
        self.assertEqual(code, 1)
        self.assertIn("dump: could not decompress it", text)
        self.assertIn("dropped trial", text)

    def test_the_server_schema_list_feeds_the_scan_and_the_scratch_schema_is_excluded(self):
        a = self.write("rev_a.sql", "DELETE FROM trial.t;\nDELETE FROM mysql.t;\n")
        code, text = self.run_main([str(self.dump), "--replace"], [a], held="trial\nmysql\n")
        self.assertEqual(code, 1)
        self.assertIn("rev_a.sql: line 2: refusing a qualified name of another schema", text)  # line 1 (trial.) passes

    def test_the_load_is_a_single_scanned_pass_and_checks_the_client_status(self):
        big = self.tmp / "big.sql.gz"
        big.write_bytes(gzip.compress(b"INSERT INTO `t` VALUES (1);\n" * 200))
        trial_import._load_dump(self.scratch(), "trial", big, {"acore_world"}, block=300)
        self.assertEqual(len(self.calls()), 1)
        bad = self.tmp / "bad2.sql.gz"
        bad.write_bytes(gzip.compress(b"SELECT 1;\n" * 100 + b"BOOM;\n"))
        with mock.patch.dict("os.environ", {"FAKE_FAIL": "BOOM"}), self.assertRaises(trial_import.TrialError) as ctx:
            trial_import._load_dump(self.scratch(), "trial", bad, set(), block=200)
        self.assertIn("dump: FAILED: ERROR 1064 *** broke on BOOM", str(ctx.exception))
        split = self.tmp / "split.sql.gz"
        split.write_bytes(gzip.compress(b"SELECT 1;\n" * 30 + b"DROP\nDATABASE acore_world;\n"))
        with self.assertRaises(trial_import.TrialError) as ctx:
            trial_import._load_dump(self.scratch(), "trial", split, {"acore_world"}, block=40)
        self.assertIn("refusing CREATE/ALTER/DROP DATABASE", str(ctx.exception))


class FilesToApplyEdgeTest(TmpCase):
    def test_a_rename_uses_the_first_name_per_hash_and_archived_files_block_it(self):
        moved = self.write("2026_12_01_00.sql")
        applied = {"b_old.sql": sha(TEXT.encode()), "a_old.sql": sha(TEXT.encode())}
        _todo, _c, renames = trial_import.files_to_apply([moved], [], applied)
        self.assertEqual(renames, {moved: "a_old.sql"})  # DBUpdater keeps the first name inserted per hash
        todo, _c, renames = trial_import.files_to_apply([moved], [], applied, archived={"a_old.sql"})
        self.assertEqual((todo, renames), ([moved], {}))  # the old file still exists (archived): a new file

    def test_module_dirs_match_the_bare_database_name(self):
        modules = self.tmp / "modules"
        sql = modules / "mod-x" / "data" / "sql"
        files = {db: self.write(f"{db}.sql", TEXT, sql / d) for db, d in
                 (("world", "world"), ("characters", "characters"), ("auth", "db-auth"), ("world2", "db_world"))}
        with mock.patch.object(update_hash.trainer_state, "MODULES_DIR", modules):
            self.assertEqual({p.name for p in update_hash.module_files("world")}, {"world.sql", "world2.sql"})
            self.assertEqual(update_hash.module_files("characters"), [files["characters"]])
            self.assertEqual(update_hash.module_files("auth"), [files["auth"]])
            world = update_hash.trainer_state.module_sql_files()
            self.assertEqual({p.name for p in world}, {"world.sql", "world2.sql"})


if __name__ == "__main__":
    unittest.main()
