"""lib/update_hash.py, check_pending.py's RE-APPLY (hash changed) listing and trial_import.py: no live DB.

Rows come from fake `updates` maps and temporary SQL files; the mysql client is never started.
"""

from __future__ import annotations

import hashlib
import io
import shutil
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

import check_pending  # noqa: E402
import trial_import  # noqa: E402
from lib import drop_guard, update_hash  # noqa: E402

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
        self.assertEqual(update_hash.parse_updates(text),
                         {"a.sql": "ABC123", "b.sql": "", "c.sql": "", "d.sql": "FF00"})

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

    def test_module_sql_is_excluded(self):
        modules = self.tmp / "modules"
        module_file = self.write("m.sql", "edited", modules / "mod-x" / "data" / "sql" / "db-world")
        with mock.patch.object(update_hash.trainer_state, "MODULES_DIR", modules):
            self.assertTrue(update_hash.is_module_file(module_file))
            self.assertEqual(update_hash.changed([module_file], {"m.sql": "AA"}), [])
            self.assertFalse(update_hash.is_module_file(self.write("p.sql")))

    def test_database_names_follow_the_environment(self):
        with mock.patch.dict("os.environ", {"DBC_TOOLS_CHARACTERS_DB": "chars_x"}):
            self.assertEqual(update_hash.database_name("characters"), "chars_x")
        with mock.patch.dict("os.environ", clear=True):
            self.assertEqual(update_hash.database_name("auth"), "acore_auth")
            self.assertEqual(update_hash.database_name("world"), "acore_world")


class CheckPendingHashTest(TmpCase):
    def run_check(self, world: dict[str, str], applied, chars=None, default_dirs=False):
        """check_pending.run over `world` files in a temp pending dir; `applied` is the world updates map (or set)."""
        pending = self.tmp / "pending_db_world"
        paths = [self.write(n, t, pending) for n, t in world.items()]
        lines: list[str] = []
        char_files = [self.write("rev_char_1.sql", TEXT, self.tmp / "pending_db_characters")] if chars else []

        def pending_files(db, pending_dir=None):
            return paths if db == "world" else char_files

        with mock.patch.object(update_hash, "pending_files", pending_files), \
                mock.patch.object(check_pending.trainer_state, "update_files", lambda pending_dir=None: paths), \
                mock.patch.object(check_pending.trainer_state, "second_pass_files", lambda pending_dir=None: paths), \
                mock.patch.object(drop_guard, "BASE_SQL_DIR", self.tmp / "base"):
            argv = [] if default_dirs else ["--pending-dir", str(pending)]
            code = check_pending.run(
                argv, command=["mysql"], applied_reader=lambda: applied, out=lines.append,
                live_reader=lambda c, tables, ids_cfg: {t: set() for t in tables},
                hashes_reader=(lambda db: chars) if chars is not None else None,
            )
        return code, "\n".join(lines)

    def test_a_changed_applied_file_is_listed_re_apply(self):
        code, text = self.run_check({"rev_a.sql": TEXT + "-- v2\n", "rev_b.sql": TEXT},
                                    {"rev_a.sql": sha(TEXT.encode()), "rev_b.sql": sha(TEXT.encode())})
        self.assertEqual(code, 0, text)
        self.assertIn("RE-APPLY (hash changed): world: rev_a.sql", text)
        self.assertNotIn("world: rev_b.sql", text)
        self.assertIn("1 pending file(s) RE-APPLY (hash changed)", text)
        self.assertIn("nothing to check", text)  # the existing output is unchanged

    def test_nothing_changed_says_so(self):
        code, text = self.run_check({"rev_a.sql": TEXT}, {"rev_a.sql": sha(TEXT.encode())})
        self.assertEqual(code, 0)
        self.assertNotIn("RE-APPLY", text)
        self.assertIn("no applied pending file changed hash (world)", text)

    def test_a_name_only_reader_skips_the_hash_test(self):
        code, text = self.run_check({"rev_a.sql": TEXT + "-- v2\n"}, {"rev_a.sql"})
        self.assertEqual(code, 0)
        self.assertNotIn("RE-APPLY", text)
        self.assertNotIn("no applied pending file changed hash", text)

    def test_a_changed_file_does_not_make_an_unapplied_one_go_unreported(self):
        code, text = self.run_check({"rev_a.sql": TEXT + "-- v2\n", "rev_new.sql": TEXT},
                                    {"rev_a.sql": sha(TEXT.encode())})
        self.assertIn("RE-APPLY (hash changed): world: rev_a.sql", text)
        self.assertIn("1 pending file(s) not applied live: rev_new.sql", text)

    def test_characters_dir_is_tested_against_its_own_table(self):
        code, text = self.run_check({"rev_a.sql": TEXT}, {"rev_a.sql": sha(TEXT.encode())},
                                    chars={"rev_char_1.sql": "0" * 40}, default_dirs=True)
        self.assertIn("RE-APPLY (hash changed): characters: rev_char_1.sql", text)
        self.assertNotIn("world: rev_a.sql", text)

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
        todo, changes = trial_import.files_to_apply([a, b, c], applied)
        self.assertEqual([p.name for p in todo], ["rev_b.sql", "rev_c.sql"])
        self.assertEqual([x.path.name for x in changes], ["rev_b.sql"])
        self.assertEqual(trial_import.summary(todo, changes),
                         "2 file(s) to apply (1 re-applied, hash changed: rev_b.sql): rev_b.sql, rev_c.sql")
        self.assertEqual(trial_import.summary([], []), "0 file(s) to apply (0 re-applied, hash changed: none): ")

    def test_schema_names(self):
        self.assertEqual(trial_import.check_schema("trial"), "trial")
        self.assertEqual(trial_import.check_schema("wc_trial"), "wc_trial")
        for bad in ("acore_world", "ACORE_AUTH", "acore_anything", "mysql", "sys", "a-b", "", "x;DROP", "a b"):
            with self.subTest(bad=bad), self.assertRaises(trial_import.TrialError):
                trial_import.check_schema(bad)

    def run_main(self, argv, files, applied, command=("mysql", "-uroot", "-psecretpw")):
        out: list[str] = []
        with mock.patch.object(drop_guard, "mysql_command", return_value=list(command) if command else None), \
                mock.patch.object(trial_import.update_hash, "read_applied", return_value=applied), \
                mock.patch.object(trial_import.trainer_state, "second_pass_files", return_value=files), \
                mock.patch.object(trial_import.subprocess, "run") as run, \
                mock.patch.object(trial_import.subprocess, "Popen") as popen:
            code = trial_import.main(argv, out=out.append)
        return code, "\n".join(out), run, popen

    def test_list_is_read_only(self):
        a = self.write("rev_a.sql", TEXT + "-- v2\n")
        code, text, run, popen = self.run_main(["--list"], [a], {"rev_a.sql": sha(TEXT.encode())})
        self.assertEqual(code, 0)
        self.assertIn("1 file(s) to apply (1 re-applied, hash changed: rev_a.sql)", text)
        run.assert_not_called()
        popen.assert_not_called()

    def test_usage_and_no_command_and_live_schema_never_reach_mysql(self):
        for argv, command, expect in ((["--bogus"], True, "Usage"), ([], True, "Usage"),
                                      (["dump.gz"], False, "no live DB command"),
                                      (["dump.gz", "--schema", "acore_world"], True, "refusing a live")):
            with self.subTest(argv=argv):
                code, text, run, _popen = self.run_main(argv, [], {}, command=("mysql",) if command else None)
                self.assertIn(code, (1, 2))
                self.assertIn(expect, text)
                run.assert_not_called()

    def test_a_missing_dump_stops_before_creating_the_schema(self):
        code, text, run, _popen = self.run_main([str(self.tmp / "nope.sql.gz")], [], {})
        self.assertEqual(code, 1)
        self.assertIn("no such dump file", text)
        run.assert_not_called()

    def test_full_run_applies_each_file_then_drops_the_scratch_schema(self):
        dump = self.tmp / "d.sql.gz"
        dump.write_bytes(b"")
        a = self.write("rev_a.sql")
        out: list[str] = []
        ok = mock.Mock(returncode=0, stderr=b"")
        with mock.patch.object(drop_guard, "mysql_command", return_value=["mysql", "-psecretpw"]), \
                mock.patch.object(trial_import.update_hash, "read_applied", return_value={}), \
                mock.patch.object(trial_import.trainer_state, "second_pass_files", return_value=[a]), \
                mock.patch.object(trial_import.subprocess, "run", return_value=ok) as run, \
                mock.patch.object(trial_import.subprocess, "Popen"):
            code = trial_import.main([str(dump), "--schema", "scratch1"], out=out.append)
        self.assertEqual(code, 0)
        self.assertEqual(out[-3:], ["OK rev_a.sql", "ALL OK", "dropped scratch1"])
        databases = [c.args[0][-1] for c in run.call_args_list]
        self.assertEqual(databases, ["-psecretpw", "scratch1", "scratch1", "-psecretpw"])  # create, dump, file, drop
        self.assertNotIn("secretpw", "\n".join(out))

    def test_failure_drops_the_schema_and_redacts_the_command(self):
        dump = self.tmp / "d.sql.gz"
        dump.write_bytes(b"")
        a = self.write("rev_a.sql")
        out: list[str] = []
        calls = {"n": 0}

        def fake_run(args, **kwargs):
            calls["n"] += 1
            if calls["n"] == 3:  # the file apply
                return mock.Mock(returncode=1, stderr=b"ERROR 1064 near -psecretpw in rev_a.sql")
            return mock.Mock(returncode=0, stderr=b"")

        with mock.patch.object(drop_guard, "mysql_command", return_value=["mysql", "-psecretpw"]), \
                mock.patch.object(trial_import.update_hash, "read_applied", return_value={}), \
                mock.patch.object(trial_import.trainer_state, "second_pass_files", return_value=[a]), \
                mock.patch.object(trial_import.subprocess, "run", side_effect=fake_run), \
                mock.patch.object(trial_import.subprocess, "Popen"):
            code = trial_import.main([str(dump), "--keep"], out=out.append)
        text = "\n".join(out)
        self.assertEqual(code, 1)
        self.assertIn("ERROR: trial_import: FAILED: ERROR 1064 near *** in rev_a.sql", text)
        self.assertNotIn("secretpw", text)
        self.assertNotIn("dropped", text)  # --keep


if __name__ == "__main__":
    unittest.main()
