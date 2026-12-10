#!/usr/bin/env python3
"""One-time setup of the restricted MySQL account that trial_import.py runs as (idempotent).

Usage:
    python3 apps/dbc-tools/trial_account.py --dry-run   # prints the SQL (password masked), changes nothing
    python3 apps/dbc-tools/trial_account.py             # creates / repairs the account
    python3 apps/dbc-tools/trial_account.py --rotate    # new random password

What it does, as the live admin account (`$DBC_TOOLS_MYSQL` / `LIVE_DB_MYSQL`, the same access path the other dbc-tools
use):
- `CREATE USER IF NOT EXISTS 'trial_import'@'localhost'` (the `docker exec ... mysql` path connects over the container's
  socket, so the host is `localhost`; `--host` only accepts `localhost`: `%` would expose it on the MySQL port);
- `REVOKE ALL PRIVILEGES, GRANT OPTION` from it (every level), then `GRANT ALL PRIVILEGES ON `trial%`.*` and
  nothing else:
  no global privilege, no GRANT OPTION, no access to acore_world, acore_characters, acore_auth or any schema whose name
  does not start with `trial`. A statement aimed at one of those fails with "access denied", whatever its spelling;
- verifies `SHOW GRANTS` is exactly the usage grant plus that one pattern grant (anything else: exit 1);
- writes a random password (secrets.token_urlsafe) to the gitignored `lib/trial_account.local.json`, mode 600, in the
  MAIN checkout (a worktree's copy would vanish with the worktree). The password is never printed and never put on a
  command line (the SQL goes in on stdin). Re-running keeps the password in that file; `--rotate` replaces it.

The scratch schema must start with `trial` (trial_import.py `--schema`, default `trial`). `_` is not a wildcard in the
grant because the pattern has none; `%` is the one wildcard.
"""

from __future__ import annotations

import secrets
import sys
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parent
sys.path.insert(0, str(TOOL_ROOT))

from lib import drop_guard, trial_account  # noqa: E402


def _quote(text: str) -> str:
    return "'" + text.replace("\\", "\\\\").replace("'", "\\'") + "'"


def statements(user: str, host: str, password: str, alter: bool) -> list[str]:
    """The setup SQL: create the account (with `password`, only when it does not exist), set the password when `alter`
    (a new or rotated one), drop every grant it holds, then give it the one pattern grant."""
    who = f"{_quote(user)}@{_quote(host)}"
    out = [f"CREATE USER IF NOT EXISTS {who} IDENTIFIED BY {_quote(password)};"]
    if alter:
        out.append(f"ALTER USER {who} IDENTIFIED BY {_quote(password)};")
    out += [
        f"REVOKE ALL PRIVILEGES, GRANT OPTION FROM {who};",
        f"GRANT ALL PRIVILEGES ON `{trial_account.GRANT_PATTERN}`.* TO {who};",
    ]
    return out


def expected_grants(user: str, host: str) -> set[str]:
    who = f"`{user}`@`{host}`"
    return {f"GRANT USAGE ON *.* TO {who}", f"GRANT ALL PRIVILEGES ON `{trial_account.GRANT_PATTERN}`.* TO {who}"}


def target_path() -> Path:
    main = drop_guard.main_checkout_root()
    return (main / trial_account.LOCAL_REL) if main is not None else trial_account.LOCAL_PATH


def main(argv: list[str], out=print, command=None, run=None) -> int:
    run = run or drop_guard.run_sql
    dry, rotate = "--dry-run" in argv, "--rotate" in argv
    host = trial_account.HOST
    if "--host" in argv:
        i = argv.index("--host")
        if i + 1 >= len(argv):
            out("ERROR: --host needs a value")
            return 2
        host = argv[i + 1]
        if host != trial_account.HOST:
            out(f"ERROR: --host {host}: only `{trial_account.HOST}` is allowed (any other host, `%` above all, "
                "would make the account reachable over the published MySQL port)")
            return 2
    unknown = [a for i, a in enumerate(argv) if a.startswith("-") and a not in ("--dry-run", "--rotate", "--host")]
    if unknown:
        out("Usage: trial_account.py [--dry-run] [--rotate] [--host HOST]")
        return 2
    user = trial_account.USER
    existing = None
    try:
        existing = trial_account.load()
    except trial_account.AccountError:
        pass
    keep = existing is not None and not rotate and existing["user"] == user and existing["host"] == host
    password = existing["password"] if keep else secrets.token_urlsafe(24)
    sql = statements(user, host, password, alter=not keep)
    path = target_path()
    if dry:
        shown = [s.replace(_quote(password), "'***'") for s in sql]
        out(f"-- trial_account.py --dry-run: nothing is run or written (account {user}@{host}, "
            f"{'password kept from the file' if keep else 'new random password'})")
        out("\n".join(shown))
        out(f"SHOW GRANTS FOR {_quote(user)}@{_quote(host)};  -- must be exactly:")
        out("\n".join(f"--   {grant}" for grant in sorted(expected_grants(user, host))))
        out(f"-- credentials file (mode 600, gitignored): {path}")
        return 0
    command = command if command is not None else drop_guard.mysql_command()
    if command is None:
        out("ERROR: trial_account: no live DB command (set $DBC_TOOLS_MYSQL or LIVE_DB_MYSQL in lib/local_config.py)")
        return 2
    try:
        if not keep:
            trial_account.write(path, user, password, host)  # first: a lost run leaves a file the next run reuses
        run(command, "\n".join(sql), "mysql")
        grants = run(command, f"SHOW GRANTS FOR {_quote(user)}@{_quote(host)};", "mysql")
    except drop_guard.GuardError as error:
        out(f"ERROR: trial_account: {str(error).replace(password, '***')}")
        return 1
    found = {line.strip() for line in grants.splitlines() if line.strip()}
    if found != expected_grants(user, host):
        out(f"ERROR: trial_account: {user}@{host} holds grants beyond the one pattern grant (or lacks it): "
            + "; ".join(sorted(found)) + " - fix by hand, then re-run")
        return 1
    out(f"trial_account: {user}@{host} has ALL PRIVILEGES on `{trial_account.GRANT_PATTERN}`.* and nothing else; "
        f"credentials in {path} (mode 600)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))
