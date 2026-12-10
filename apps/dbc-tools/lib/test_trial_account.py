"""lib/trial_account.py and trial_account.py (the one-time setup): no live DB, fake runner and temp files."""

from __future__ import annotations

import json
import os
import shutil
import stat
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

import trial_account as setup_script  # noqa: E402  (apps/dbc-tools/trial_account.py)
from lib import drop_guard, trial_account  # noqa: E402

LIVE = ["docker", "exec", "-i", "ac-database", "mysql", "-uroot", "-prootpw"]
CREDS = {"user": "trial_import", "password": "pw-secret", "host": "localhost"}


class ClientTest(unittest.TestCase):
    def test_docker_exec_gets_the_environment_flag_and_no_secret_on_the_command_line(self):
        argv, env = trial_account.client(LIVE, CREDS)
        self.assertEqual(argv, ["docker", "exec", "-e", "MYSQL_PWD", "-i", "ac-database", "mysql", "-utrial_import"])
        self.assertEqual(env["MYSQL_PWD"], "pw-secret")
        self.assertNotIn("pw-secret", " ".join(argv))
        self.assertNotIn("rootpw", " ".join(argv))  # the live credentials are dropped, not reused
        self.assertNotIn("-uroot", argv)

    def test_a_plain_client_keeps_its_prefix(self):
        argv, env = trial_account.client(["/usr/bin/mysql", "-h", "db", "-uroot", "-px"], CREDS)
        self.assertEqual(argv, ["/usr/bin/mysql", "-utrial_import"])
        self.assertEqual(env["MYSQL_PWD"], "pw-secret")

    def test_no_mysql_word_is_an_error(self):
        with self.assertRaises(trial_account.AccountError):
            trial_account.client(["psql", "-U", "x"], CREDS)

    def test_schema_names_must_start_with_the_granted_prefix(self):
        for good in ("trial", "trial_x", "trial2"):
            self.assertTrue(trial_account.SCHEMA_RE.match(good), good)
        for bad in ("scratch_compare", "acore_world", "Trial", "xtrial", "trial-x", "trial%", ""):
            self.assertFalse(trial_account.SCHEMA_RE.match(bad), bad)


class FileTest(unittest.TestCase):
    def setUp(self):
        self.tmp = Path(tempfile.mkdtemp())
        self.addCleanup(shutil.rmtree, self.tmp)
        self.path = self.tmp / "lib" / "trial_account.local.json"

    def test_write_is_mode_600_and_load_reads_it_back(self):
        trial_account.write(self.path, "trial_import", "pw-secret", "localhost")
        self.assertEqual(stat.S_IMODE(os.stat(self.path).st_mode), 0o600)
        with mock.patch.object(trial_account, "candidate_paths", return_value=[self.path]):
            self.assertEqual(trial_account.load(), CREDS)

    def test_a_missing_file_names_the_setup_script(self):
        with mock.patch.object(trial_account, "candidate_paths", return_value=[self.path]), \
                self.assertRaises(trial_account.AccountError) as ctx:
            trial_account.load()
        self.assertIn("trial_account.py", str(ctx.exception))

    def test_a_broken_or_incomplete_file_is_refused(self):
        self.path.parent.mkdir(parents=True)
        for text in ("not json", json.dumps({"user": "x"})):
            self.path.write_text(text)
            with mock.patch.object(trial_account, "candidate_paths", return_value=[self.path]), \
                    self.assertRaises(trial_account.AccountError) as ctx:
                trial_account.load()
            self.assertIn("trial_account.py", str(ctx.exception))
            self.assertNotIn("pw-secret", str(ctx.exception))

    def test_the_credentials_file_is_gitignored(self):
        ignore = (drop_guard.REPO_ROOT / ".gitignore").read_text()
        self.assertIn("/apps/dbc-tools/lib/trial_account.local.json", ignore.splitlines())


class SetupScriptTest(unittest.TestCase):
    def setUp(self):
        self.tmp = Path(tempfile.mkdtemp())
        self.addCleanup(shutil.rmtree, self.tmp)
        self.path = self.tmp / "trial_account.local.json"
        patches = [mock.patch.object(setup_script, "target_path", return_value=self.path),
                   mock.patch.object(trial_account, "candidate_paths", return_value=[self.path])]
        for patch in patches:
            patch.start()
            self.addCleanup(patch.stop)
        self.sql: list[str] = []
        self.grants = ("GRANT USAGE ON *.* TO `trial_import`@`localhost`\n"
                       "GRANT ALL PRIVILEGES ON `trial%`.* TO `trial_import`@`localhost`\n")

    def run_setup(self, argv, grants=None, error=None):
        out: list[str] = []

        def run(command, sql, database=None, header=False):
            self.sql.append(sql)
            if error and "GRANT" in sql and "SHOW" not in sql:
                raise drop_guard.GuardError(error)
            return (grants if grants is not None else self.grants) if sql.startswith("SHOW GRANTS") else ""

        code = setup_script.main(argv, out=out.append, command=["mysql"], run=run)
        return code, "\n".join(out)

    def test_dry_run_masks_the_password_and_changes_nothing(self):
        code, text = self.run_setup(["--dry-run"])
        self.assertEqual(code, 0)
        self.assertEqual(self.sql, [])
        self.assertFalse(self.path.exists())
        self.assertIn("CREATE USER IF NOT EXISTS 'trial_import'@'localhost' IDENTIFIED BY '***';", text)
        self.assertIn("GRANT ALL PRIVILEGES ON `trial%`.* TO 'trial_import'@'localhost';", text)
        self.assertIn("REVOKE ALL PRIVILEGES, GRANT OPTION FROM 'trial_import'@'localhost';", text)
        self.assertNotIn("GRANT OPTION TO", text)
        self.assertNotIn("ON *.*", text.replace("GRANT USAGE ON *.*", ""))  # no global privilege is granted

    def test_a_real_run_writes_a_600_file_and_never_prints_the_password(self):
        code, text = self.run_setup([])
        self.assertEqual(code, 0, text)
        data = json.loads(self.path.read_text())
        self.assertEqual(stat.S_IMODE(os.stat(self.path).st_mode), 0o600)
        self.assertGreaterEqual(len(data["password"]), 24)
        self.assertNotIn(data["password"], text)
        self.assertIn(data["password"], self.sql[0])  # the SQL (stdin) holds it, no command line does
        self.assertIn("ALTER USER", self.sql[0])
        self.assertEqual(data["user"], "trial_import")

    def test_a_second_run_keeps_the_password_and_does_not_alter_it(self):
        self.run_setup([])
        first = json.loads(self.path.read_text())["password"]
        self.sql.clear()
        code, _text = self.run_setup([])
        self.assertEqual(code, 0)
        self.assertEqual(json.loads(self.path.read_text())["password"], first)
        self.assertNotIn("ALTER USER", self.sql[0])
        self.assertIn("GRANT ALL PRIVILEGES ON `trial%`.*", self.sql[0])  # the grants are re-asserted

    def test_rotate_replaces_the_password(self):
        self.run_setup([])
        first = json.loads(self.path.read_text())["password"]
        self.run_setup(["--rotate"])
        self.assertNotEqual(json.loads(self.path.read_text())["password"], first)

    def test_extra_grants_fail_the_verification(self):
        extra = self.grants + "GRANT SELECT ON `acore_world`.* TO `trial_import`@`localhost`\n"
        code, text = self.run_setup([], grants=extra)
        self.assertEqual(code, 1)
        self.assertIn("holds grants beyond the one pattern grant", text)

    def test_a_db_error_is_reported_without_the_password(self):
        self.run_setup(["--dry-run"])  # no state
        pw_holder = {}

        def run(command, sql, database=None, header=False):
            pw_holder["pw"] = json.loads(self.path.read_text())["password"]
            raise drop_guard.GuardError(f"mysql failed (1): near '{pw_holder['pw']}' at line 1")

        out: list[str] = []
        code = setup_script.main([], out=out.append, command=["mysql"], run=run)
        self.assertEqual(code, 1)
        self.assertNotIn(pw_holder["pw"], "\n".join(out))
        self.assertIn("***", "\n".join(out))

    def test_a_wildcard_host_is_refused(self):
        for host in ("%", "10.0.0.1"):
            code, text = self.run_setup(["--host", host])
            self.assertEqual(code, 2)
            self.assertIn("only `localhost` is allowed", text)
        self.assertEqual(self.sql, [])
        self.assertEqual(self.run_setup(["--host", "localhost", "--dry-run"])[0], 0)

    def test_bad_arguments(self):
        code, text = self.run_setup(["--bogus"])
        self.assertEqual(code, 2)
        self.assertIn("Usage", text)

    def test_grants_in_the_expectation_are_exactly_usage_and_the_pattern(self):
        expected = setup_script.expected_grants("trial_import", "localhost")
        self.assertEqual(expected, set(self.grants.strip().splitlines()))


if __name__ == "__main__":
    unittest.main()
