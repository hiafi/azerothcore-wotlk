"""The restricted MySQL account the trial import (trial_import.py) runs as.

`trial_import.py` creates, fills and drops a scratch schema. Run as the live root account, a stray `USE acore_world`
or `DROP DATABASE acore_world` in a dump or a pending file would reach the live schemas, and no text scan can promise
to catch every spelling. So every statement that touches the scratch schema runs as this account instead:
`ALL PRIVILEGES` on the schema pattern `` `trial%`.* `` and nothing else (no global privilege, no GRANT OPTION), so the
server itself answers "access denied" to anything aimed at another schema, whatever its spelling.

`apps/dbc-tools/trial_account.py` creates the account once (see its docstring) and writes the random password to the
gitignored `lib/trial_account.local.json` (mode 600). This module reads that file and builds the client command.

The password never goes on a command line. The client command is the live one (`$DBC_TOOLS_MYSQL` / `LIVE_DB_MYSQL`,
e.g. `docker exec -i ac-database mysql -uroot -p...`) with its credentials dropped: the user is passed as `-u<user>` and
the password in the `MYSQL_PWD` environment variable of the client process; for `docker exec` the flag `-e MYSQL_PWD`
(no value) is inserted, which makes the docker CLI copy the variable from its own environment. `ps` therefore shows
`docker exec -e MYSQL_PWD -i ac-database mysql -utrial_import` with no secret, and an exec instance's `docker`
inspection holds the arguments, not the environment. (Process environments are readable by the same user and root only.)
"""

from __future__ import annotations

import json
import os
import re
from pathlib import Path

from . import drop_guard

USER = "trial_import"
HOST = "localhost"  # `docker exec ... mysql` connects over the container's unix socket: localhost
PREFIX = "trial"  # the granted schema pattern is `trial%`
GRANT_PATTERN = f"{PREFIX}%"
SCHEMA_RE = re.compile(rf"^{PREFIX}[A-Za-z0-9_]{{0,40}}$")
LOCAL_REL = Path("apps") / "dbc-tools" / "lib" / "trial_account.local.json"
LOCAL_PATH = drop_guard.REPO_ROOT / LOCAL_REL
SETUP_HINT = "run `python3 apps/dbc-tools/trial_account.py` once (it creates the restricted MySQL account)"


class AccountError(Exception):
    """The account is not set up or its client command cannot be built; the message is safe to print."""


def candidate_paths() -> list[Path]:
    """This checkout's credentials file, then the main checkout's (a worktree uses the main one)."""
    paths = [LOCAL_PATH]
    main = drop_guard.main_checkout_root()
    if main is not None and (main / LOCAL_REL) != LOCAL_PATH:
        paths.append(main / LOCAL_REL)
    return paths


def load() -> dict:
    """`{user, password, host}` from the credentials file, or AccountError naming trial_account.py."""
    for path in candidate_paths():
        if path.is_file():
            try:
                data = json.loads(path.read_text(encoding="utf-8"))
            except (OSError, ValueError):
                raise AccountError(f"the credentials file {path.name} is unreadable: {SETUP_HINT} with --rotate") \
                    from None
            if data.get("user") and data.get("password"):
                return {"user": str(data["user"]), "password": str(data["password"]), "host": data.get("host", HOST)}
            raise AccountError(f"the credentials file {path.name} is incomplete: {SETUP_HINT} with --rotate")
    raise AccountError(f"no restricted MySQL account is set up: {SETUP_HINT}")


def write(path: Path, user: str, password: str, host: str) -> None:
    """Writes the credentials file with mode 600 (created that way, never wider)."""
    path.parent.mkdir(parents=True, exist_ok=True)
    fd = os.open(path, os.O_WRONLY | os.O_CREAT | os.O_TRUNC, 0o600)
    with os.fdopen(fd, "w", encoding="utf-8") as handle:
        json.dump({"user": user, "password": password, "host": host}, handle)
        handle.write("\n")
    os.chmod(path, 0o600)


def client(command: list[str], creds: dict) -> tuple[list[str], dict]:
    """`(argv, env)` of a mysql client that connects as the restricted account, from the live access path `command`
    (everything up to its `mysql` / `mariadb` word is kept; the live credentials after it are dropped)."""
    index = next((i for i, word in enumerate(command) if Path(word).name in ("mysql", "mariadb")), None)
    if index is None:
        raise AccountError("the live client command has no `mysql` word to build the restricted client from")
    head = list(command[:index + 1])
    if len(head) >= 2 and Path(head[0]).name == "docker" and head[1] == "exec":
        head[2:2] = ["-e", "MYSQL_PWD"]  # the value comes from the docker CLI's own environment, not its arguments
    argv = [*head, f"-u{creds['user']}"]
    return argv, {**os.environ, "MYSQL_PWD": creds["password"]}


def secrets(creds: dict) -> set[str]:
    return {creds["password"]}
