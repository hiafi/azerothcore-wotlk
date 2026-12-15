---
name: dbc-deploy
description: Full content-pipeline deploy — run dbc-tools generate.py, rebuild worldserver only if C++ also changed, apply pending DB migrations via db-import, bring the server back up, and monitor the boot. Use when the user asks to deploy dbc-tools changes, run generate and migrate, push a spell/talent data change live, or says "generate, rebuild, migrate and monitor".
metadata:
  version: "1.0"
---

# dbc-deploy

Wraps the full loop for getting a `apps/dbc-tools/source/**` (or hand-added
`pending_db_world/*.sql`) change live: **generate → (rebuild) → migrate → boot → monitor**. Read
`.agents/docs/systems/dbc-tools.md` and `apps/dbc-tools/README.md` first if you haven't already —
this skill is the deploy mechanics, not the data-authoring rules (classmask scoping etc. — see the
`classmask-scope-audit` skill for that).

Per `AGENTS.md`, only run this when explicitly asked.

**Two realms.** Classic (realm 1, `ac-worldserver`) and Classless (realm 2, `ac-worldserver-classless`, Classless
Hero HC9) share `acore_auth`, `acore_world`, `env/dist/etc` and the worldserver image; each has its own characters and
playerbots databases (Classless: `acore_characters_classless`, `acore_playerbots_classless`, set as `AC_*`
environment overrides in `docker-compose.override.yml`). So one generate, one world import, then the Classless
characters import, and both worldservers restart. Realm 2's services sit in the compose profile `classless`, so every
compose command that names them carries `--profile classless`. The Bash tool starts a fresh shell for every call, so
each block below is self-contained: it spells out the service names and sets no variable a later block needs.

## Step 1 — Generate

```bash
cd apps/dbc-tools && .venv/bin/python3 generate.py
```

(fall back to plain `python3 generate.py` if `.venv` doesn't exist). This reconciles every
`source/spells/*.csv` and `source/talents/*.yaml` entry against what's actually live and, only for
what changed, emits a new `data/sql/updates/pending_db_world/rev_*.sql` file plus (if the relevant
base DBCs were extracted into `var/extractors/dbc/`) an updated `var/dbc-patch/`. **If nothing
changed, it says so and produces no new file — that's success, not a bug**, don't go looking for a
migration that was never meant to exist.

**Read the output before moving on.** A `WARNING:` line means `lib/lint.py`'s
`check_classmask_scoping` (or another check) found a likely-broken `SpellMod` scoping — almost
always a real bug (see the `classmask-scope-audit` skill), not noise. Stop and flag it to the user
rather than deploying through it, unless they've explicitly said to proceed anyway.

### Step 1b — Class Advancement data check (warning only)

The talent window's data table (`client/ui-overrides/Interface/FrameXML/ClassAdvancementData.lua`, shipped in
patch-X) is written by a standalone script that `generate.py` does not run, so a talent, trainer or skill line change
leaves it stale. Check it after every generate:

```bash
apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/write_class_advancement.py --check
```

(skip if the script is not on this branch). Exit 0: current. Exit 1: the table is stale. **This never blocks the
deploy.** Say so in the report (Step 6), and tell the user that the window shows the old trees and abilities until
someone reruns the script without `--check`, commits the regenerated file in wow-client-ui and rebuilds patch-X.

## Step 2 — Decide whether a rebuild is needed

Content that's pure DBC/SQL data (new spell/talent rows, retuned values, a `SpellMod`) is **fully
live from the SQL migration alone** once imported — `ObjectMgr`/`SpellMgr` load `spell_dbc`/
`talent_dbc` etc. as a DB overlay at boot, no C++ involved. A rebuild is only needed when the change
also touches a `.cpp`/`.h` file (a new `AuraScript`/`SpellScript` hook, `Register()` binding, engine
code) — extremely common in this fork's reworks (a new spell id usually pairs with a new script),
but not universal.

Check what's actually changed:

```bash
git status --short -- src/
```

- **Nonempty** → C++ changed. Follow the `rebuild-worldserver` skill for the build (Steps 0-3 of
  that skill), but **stop before its Step 4** (bringing the container back up) — migrations need to
  land first, and the container should come back up already pointed at the post-migration DB.
- **Empty** → data-only. Skip straight to Step 3; no image rebuild needed, only the restart in
  Step 4.

## Step 3 — Apply the migration

First check the pending revs against the live DB. A rev written before another branch's rows went live
would delete or revert them:

```bash
apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/check_pending.py
```

Exit 0 means import. Exit 1 means stop: rebase and regenerate the stale branch (it names the rev and the rows).
Exit 2 means the DB command failed; fix that first. Pass `--allow-drop` only when the removal is deliberate.

`ac-db-import`'s image bind-mounts the host `./data` directory (see
`docker-compose.override.yml`'s comment on this), so a new `pending_db_world/*.sql` file takes
effect on a plain run — **no image rebuild needed for this step even when Step 2 also rebuilt
worldserver for unrelated C++ changes**.

Characters SQL must land with the worldservers stopped: a running server saves its in-memory state back over the
rows (memory: db-import applies uncommitted SQL). So if this lists any file, stop both worldservers first:

```bash
ls data/sql/updates/pending_db_characters/*.sql 2>/dev/null \
    && docker compose --profile classless stop ac-worldserver ac-worldserver-classless
```

Then the two imports, one after the other, each a one-shot container that exits when done:

```bash
docker compose --profile classless up --no-deps ac-db-import
test "$(docker inspect -f '{{.State.ExitCode}}' ac-db-import)" = 0 \
    && docker compose --profile classless up --no-deps ac-db-import-classless
docker inspect -f '{{.Name}} exit={{.State.ExitCode}} finished={{.State.FinishedAt}}' \
    ac-db-import ac-db-import-classless
```

- `ac-db-import` applies auth, world and the Classic characters DB.
- `ac-db-import-classless` applies only `pending_db_characters` / `updates/db_characters` to
  `acore_characters_classless` (`AC_UPDATES_ENABLE_DATABASES` is characters only), so world and auth are never imported
  twice. A deploy with no characters SQL still runs it; it then reports nothing to apply.
- Judge success by the `exit=` values (both 0, both `finished` just now), not by `docker compose up`'s own exit code:
  a failed one-shot can still leave that at 0. A failed `ac-db-import` skips the Classless import.

Confirm each actually applied its files:

```bash
for i in ac-db-import ac-db-import-classless; do
    echo "== $i"; docker compose --profile classless logs $i --since 10m | grep -iE "rev_|error|fail"
done
```

If it fails with something like `Duplicate column`/`Table already exists` on a file that should be
new, stop — that's very likely the DB already having the change applied outside the tracked
migration path. Read `docs/bugs-and-fixes.md`'s "`db-import` fails with..." entry before doing
anything else; the fix is almost never "delete the file and re-run."

## Step 4 — Bring worldserver up and monitor

If Step 2 found C++ changes and you already ran the `rebuild-worldserver` skill's build step, its
image is already built — just do that skill's Steps 4-6 now (start, wait for `ready...`, check for
DBC/script validation errors in the boot log).

If Step 2 was data-only (no rebuild), the existing image is fine — just restart both worldservers so they
re-read the DB overlay they load at boot. Both realms load the world DB, so both restart even for a world-only
change. `up -d` re-runs both imports first (both worldservers `depends_on` them); after Step 3 they find nothing left
to apply.

```bash
docker compose --profile classless stop ac-worldserver ac-worldserver-classless
docker compose --profile classless up -d ac-worldserver ac-worldserver-classless; echo rc=$?
docker inspect -f '{{.Name}} exit={{.State.ExitCode}}' ac-db-import ac-db-import-classless
```

Wait for each boot, reading only the log of the current start (`docker logs` keeps every earlier run, and a stop +
start keeps the old `ready...` line), then grep that boot for validation errors:

```bash
for c in ac-worldserver ac-worldserver-classless; do
    since=$(docker inspect -f '{{.State.StartedAt}}' $c)
    timeout 300 bash -c "until docker logs --since '$since' $c 2>&1 | grep -q 'ready\.\.\.'; do sleep 2; done" \
        && echo "$c ready" || echo "$c NOT ready"
    docker logs --since "$since" $c 2>&1 | grep -iE "did not match dbc effect data|error|warn"
done
```

Then check that each stays up: the same RestartCount and status 1-2 minutes later.

```bash
docker inspect -f '{{.Name}} {{.State.Status}} restarts={{.RestartCount}} started={{.State.StartedAt}}' \
    ac-worldserver ac-worldserver-classless
```

## Step 5 — Client patch (only if this changed something the client renders)

A new spell/talent's **name, icon, tooltip, or talent-tree position** needs the client-side DBC
patch too, not just the SQL (see `apps/dbc-tools/README.md`'s "Why this works the way it does") —
pure server-side tuning (damage, proc chance, a C++ hook's behavior) does not. **A tooltip's
displayed *numbers* count as client-visible too**, not just its name/icon/position — any
`EffectBasePoints`/`EffectRealPointsPerLevel`/`EffectBonusMultiplier`/description-text change
(e.g. a potency conversion) needs this step. If this deploy included client-visible changes and a
`patch-service` instance is running for this environment (`docker ps --filter name=patch-` —
gitignored, per-operator, not always present), trigger an immediate manifest refresh rather than
waiting for its timer:

```bash
docker exec patch-manifest-gen python3 /manifest_gen.py
```

**Must run inside that container, not on the host** — `manifest_gen.py` defaults `PATCH_ROOT` to
the current directory, so a host-side run from the repo silently walks the whole checkout instead
of the real patch directory and writes a bogus `manifest.txt` into the repo root; the real
`patch-root/manifest.txt` is root-owned by the container besides. See `docs/bugs-and-fixes.md`'s
entry on this (found 2026-10-01) before trying the host-side command again. Confirm it worked:

```bash
sha256sum patch-root/Data/patch-Z.mpq   # compare against the patch-Z.mpq line in:
grep patch-Z patch-root/manifest.txt
```

Skip this step entirely if no `patch-` containers are running, or the change was server-only.

## Step 5b — Class game tables (patch-Y), only if `class-rows.tsv` exists

A class declared with `gt_class_rows()` (Classless Hero) ships its client half through `patch_gt_tables.py`, not
`generate.py`: the character sheet's crit and regen numbers come from patch-Y. If this file exists, run the step on
every deploy, even when this generate run did not change it (generate prints a reminder while it exists):

```bash
ls apps/dbc-tools/var/dbc-patch/gt-tables/class-rows.tsv   # absent: skip this step
```

Export the live values as that script's docstring describes (`--server-values`), run it with `--check` first, then
without. It reads `class-rows.tsv` by default (`--class-rows`). When the file is gone but patch-Y still carries class
rows (a declaration was dropped; the server rows were restored to stock by the prune), run it once more so patch-Y goes
back to stock too. Then refresh the manifest as in Step 5. Skip when no `gt_class_rows()` was ever declared.

## Step 6 — Report

State plainly, in order: what `generate.py` produced (or "nothing changed"), whether the Class Advancement
data is current (Step 1b), whether a rebuild ran
and its result, whether each import applied cleanly, each realm's restart/boot result, and whether the
client patch step ran (and patch-Y, Step 5b, when `class-rows.tsv` exists). If any step was skipped, say which and
why (e.g. "no rebuild — this was data-only").
