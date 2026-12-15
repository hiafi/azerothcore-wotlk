#!/usr/bin/env python3
"""
Writes the Classless Hero's (class 10) world-DB creation rows, computed from the live tables (lib/hero_class_stats.py
has the rules): `player_class_stats` levels 1-80, `playercreateinfo` and `playercreateinfo_action`. Read-only on the
database: SELECTs through a mysql client command.

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/write_hero_class_stats.py \\
        --mysql "mysql -h127.0.0.1 -P3307 -uroot -p<password>" --out data/sql/updates/pending_db_world/rev_N.sql

- `--mysql` defaults to `$DBC_TOOLS_MYSQL` (the replay_diff.py convention); `--database` to `acore_world`.
- Without `--out` the SQL goes to stdout. `--check FILE` writes nothing and exits 1 when FILE differs.
- `--stats-only` writes only the `player_class_stats` rows (the HC11 migration, rulings 86B and 88A:
  data/sql/updates/pending_db_world/rev_classless_hero_template.sql). Without it, all three tables (the HC2 file,
  rev_classless_hero_creation.sql, applied and frozen: its stats rows now differ from the current rules).
- Class 10's own rows are ignored, so a rerun after the import gives the same file.
"""

from __future__ import annotations

import argparse
import os
import shlex
import subprocess
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

from lib import hero_class_stats, replay_diff  # noqa: E402


def run_sql(mysql: list[str], database: str, sql: str) -> list[dict]:
    done = subprocess.run([*mysql, "-B", "--default-character-set=utf8mb4", database], input=sql,
                          capture_output=True, text=True, check=False)
    if done.returncode:
        raise SystemExit(f"write_hero_class_stats.py: mysql failed ({done.returncode}): {done.stderr.strip()}")
    return replay_diff.parse_mysql_batch(done.stdout)


def build(mysql: list[str], database: str, stats_only: bool = False) -> str:
    hero = hero_class_stats.HERO
    stats = run_sql(mysql, database, f"SELECT * FROM player_class_stats WHERE Class <> {hero};")
    stat_rows = hero_class_stats.hero_rows({(int(r["Class"]), int(r["Level"])): r for r in stats})
    if stats_only:
        return hero_class_stats.render_stats_migration(stat_rows)
    infos = run_sql(mysql, database, f"SELECT * FROM playercreateinfo WHERE class <> {hero};")
    actions = run_sql(mysql, database, f"SELECT * FROM playercreateinfo_action WHERE class <> {hero};")
    info_rows = hero_class_stats.create_info_rows({(int(r["race"]), int(r["class"])): r for r in infos})
    action_rows = hero_class_stats.action_rows(actions)
    return hero_class_stats.render_migration(stat_rows, info_rows, action_rows)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--mysql", default=os.environ.get("DBC_TOOLS_MYSQL"), help="mysql client command")
    parser.add_argument("--database", default="acore_world")
    parser.add_argument("--out", type=Path, help="the migration file to write (default: stdout)")
    parser.add_argument("--check", type=Path, help="compare with this file instead of writing")
    parser.add_argument("--stats-only", action="store_true",
                        help="only the player_class_stats rows (the HC11 migration)")
    args = parser.parse_args()
    if not args.mysql:
        parser.error("--mysql (or $DBC_TOOLS_MYSQL) is required")
    sql = build(shlex.split(args.mysql), args.database, args.stats_only)
    if args.check:
        same = args.check.is_file() and args.check.read_text() == sql
        print(f"{args.check}: {'up to date' if same else 'differs'}")
        return 0 if same else 1
    if args.out:
        args.out.write_text(sql)
        print(f"wrote {args.out}")
    else:
        sys.stdout.write(sql)
    return 0


if __name__ == "__main__":
    sys.exit(main())
